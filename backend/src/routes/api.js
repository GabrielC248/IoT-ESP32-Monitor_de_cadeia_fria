const express = require('express');
const { Op } = require('sequelize');
const { Dispositivo, Leitura, EventoPorta, Excursao } = require('../models');
const { autenticarUsuario, autenticarDispositivo } = require('../middlewares/auth');

const router = express.Router();

// Controle em memória do tempo fora da faixa por dispositivo
const estadoTemp = {};

// ROTA DO ESP32: Receber leituras (protegida por x-api-key)
router.post('/leituras', autenticarDispositivo, async (req, res) => {
  try {
    const disp = req.dispositivo;
    const {
      temp_interna,
      temp_externa = null,
      umidade_interna = null,
      umidade_externa = null,
      porta_aberta = false,
      luz_interna = null,
      alarme_local = false
    } = req.body;

    if (temp_interna === undefined || temp_interna === null) {
      return res.status(400).json({ erro: 'temp_interna é obrigatória' });
    }

    const agora = new Date();
    const porta = Boolean(porta_aberta);
    const luzDetectada = luz_interna !== null && Number(luz_interna) > 500;

    // 1. Eventos de Porta (abre/fecha)
    const eventoPortaAberto = await EventoPorta.findOne({
      where: { dispositivo_id: disp.id, fechada_em: null },
      order: [['aberta_em', 'DESC']]
    });

    if (porta && !eventoPortaAberto) {
      await EventoPorta.create({
        dispositivo_id: disp.id,
        aberta_em: agora,
        luz_detectada: luzDetectada
      });
    } else if (!porta && eventoPortaAberto) {
      const duracao = Math.round((agora - new Date(eventoPortaAberto.aberta_em)) / 1000);
      await eventoPortaAberto.update({ fechada_em: agora, duracao_seg: duracao });
    }

    // 2. Regra de Temperatura com Histerese e Tempo Mínimo
    const excursaoAtiva = await Excursao.findOne({
      where: { dispositivo_id: disp.id, ativa: true },
      order: [['inicio', 'DESC']]
    });

    const foraAlta = temp_interna > disp.temp_max;
    const foraBaixa = temp_interna < disp.temp_min;
    const dentroComHisterese =
      temp_interna <= disp.temp_max - disp.histerese &&
      temp_interna >= disp.temp_min + disp.histerese;

    let statusCalculado = 'CONFORME';

    if (excursaoAtiva) {
      if (dentroComHisterese && !porta) {
        const duracao = Math.round((agora - new Date(excursaoAtiva.inicio)) / 1000);
        await excursaoAtiva.update({ fim: agora, duracao_seg: duracao, ativa: false });
        estadoTemp[disp.id] = null;
        statusCalculado = 'CONFORME';
      } else {
        await excursaoAtiva.update({
          temp_max: Math.max(excursaoAtiva.temp_max ?? temp_interna, temp_interna),
          temp_min: Math.min(excursaoAtiva.temp_min ?? temp_interna, temp_interna),
          duracao_seg: Math.round((agora - new Date(excursaoAtiva.inicio)) / 1000)
        });
        statusCalculado = 'EXCURSAO';
      }
    } else {
      const portaTempoExcedido =
        eventoPortaAberto &&
        (agora - new Date(eventoPortaAberto.aberta_em)) / 1000 >= disp.tempo_max_porta_seg;

      if (foraAlta || foraBaixa) {
        if (!estadoTemp[disp.id]) estadoTemp[disp.id] = agora;
        const segFora = (agora - estadoTemp[disp.id]) / 1000;

        if (segFora >= disp.tempo_min_excursao_seg) {
          await Excursao.create({
            dispositivo_id: disp.id,
            tipo: foraAlta ? 'TEMPERATURA_ALTA' : 'TEMPERATURA_BAIXA',
            inicio: estadoTemp[disp.id],
            temp_max: temp_interna,
            temp_min: temp_interna,
            duracao_seg: Math.round(segFora),
            ativa: true
          });
          statusCalculado = 'EXCURSAO';
        } else {
          statusCalculado = 'ATENCAO';
        }
      } else if (portaTempoExcedido) {
        await Excursao.create({
          dispositivo_id: disp.id,
          tipo: 'PORTA_ABERTA',
          inicio: eventoPortaAberto.aberta_em,
          temp_max: temp_interna,
          temp_min: temp_interna,
          duracao_seg: Math.round((agora - new Date(eventoPortaAberto.aberta_em)) / 1000),
          ativa: true
        });
        statusCalculado = 'EXCURSAO';
      } else {
        estadoTemp[disp.id] = null;
        statusCalculado = porta ? 'ATENCAO' : 'CONFORME';
      }
    }

    // 3. Salva a leitura
    const leitura = await Leitura.create({
      dispositivo_id: disp.id,
      temp_interna,
      temp_externa,
      umidade_interna,
      umidade_externa,
      porta_aberta: porta,
      luz_interna,
      alarme_local: Boolean(alarme_local),
      status_calculado: statusCalculado,
      lido_em: agora
    });

    return res.status(201).json({ ok: true, status: statusCalculado, leitura });
  } catch (err) {
    return res.status(500).json({ erro: 'Erro ao salvar leitura', detalhes: err.message });
  }
});

// ROTAS DO FRONTEND (protegidas por JWT)

// Status atual para o Dashboard
router.get('/status', autenticarUsuario, async (req, res) => {
  try {
    const dispositivo = await Dispositivo.findOne();
    if (!dispositivo) return res.status(404).json({ erro: 'Nenhum dispositivo cadastrado' });

    const ultimaLeitura = await Leitura.findOne({
      where: { dispositivo_id: dispositivo.id },
      order: [['lido_em', 'DESC']]
    });

    const excursaoAtiva = await Excursao.findOne({
      where: { dispositivo_id: dispositivo.id, ativa: true },
      order: [['inicio', 'DESC']]
    });

    return res.json({
      dispositivo,
      ultimaLeitura,
      status: ultimaLeitura ? ultimaLeitura.status_calculado : 'CONFORME',
      excursaoAtiva
    });
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Listar leituras (últimas 60 ou por período ?inicio=...&fim=...)
router.get('/leituras', autenticarUsuario, async (req, res) => {
  try {
    const { inicio, fim, limite = 60 } = req.query;
    const where = {};
    if (inicio || fim) {
      where.lido_em = {};
      if (inicio) where.lido_em[Op.gte] = new Date(inicio);
      if (fim) where.lido_em[Op.lte] = new Date(fim);
    }

    const leituras = await Leitura.findAll({
      where,
      order: [['lido_em', 'DESC']],
      limit: inicio || fim ? 2000 : Number(limite)
    });

    return res.json(leituras.reverse());
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Listar excursões
router.get('/excursoes', autenticarUsuario, async (req, res) => {
  try {
    const { inicio, fim } = req.query;
    const where = {};
    if (inicio || fim) {
      where.inicio = {};
      if (inicio) where.inicio[Op.gte] = new Date(inicio);
      if (fim) where.inicio[Op.lte] = new Date(fim);
    }

    const excursoes = await Excursao.findAll({ where, order: [['inicio', 'DESC']] });
    return res.json(excursoes);
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Listar eventos de porta
router.get('/eventos-porta', autenticarUsuario, async (req, res) => {
  try {
    const eventos = await EventoPorta.findAll({
      order: [['aberta_em', 'DESC']],
      limit: 50
    });
    return res.json(eventos);
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Atualizar configuração da faixa e alarmes
router.put('/dispositivos/:id/config', autenticarUsuario, async (req, res) => {
  try {
    const dispositivo = await Dispositivo.findByPk(req.params.id);
    if (!dispositivo) return res.status(404).json({ erro: 'Dispositivo não encontrado' });

    const { temp_min, temp_max, histerese, tempo_min_excursao_seg, tempo_max_porta_seg } = req.body;
    await dispositivo.update({
      temp_min: temp_min ?? dispositivo.temp_min,
      temp_max: temp_max ?? dispositivo.temp_max,
      histerese: histerese ?? dispositivo.histerese,
      tempo_min_excursao_seg: tempo_min_excursao_seg ?? dispositivo.tempo_min_excursao_seg,
      tempo_max_porta_seg: tempo_max_porta_seg ?? dispositivo.tempo_max_porta_seg
    });

    return res.json(dispositivo);
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Exportar relatório em CSV
router.get('/relatorios/csv', autenticarUsuario, async (req, res) => {
  try {
    const { inicio, fim } = req.query;
    const where = {};
    if (inicio || fim) {
      where.lido_em = {};
      if (inicio) where.lido_em[Op.gte] = new Date(inicio);
      if (fim) where.lido_em[Op.lte] = new Date(fim);
    }

    const leituras = await Leitura.findAll({ where, order: [['lido_em', 'ASC']] });
    const cabecalho = 'Data_Hora;Temp_Interna_C;Umidade_Interna_%;Temp_Externa_C;Umidade_Externa_%;Porta_Aberta;Luz_Interna;Status\n';
    const linhas = leituras
      .map((l) =>
        [
          new Date(l.lido_em).toLocaleString('pt-BR'),
          l.temp_interna,
          l.umidade_interna ?? '',
          l.temp_externa ?? '',
          l.umidade_externa ?? '',
          l.porta_aberta ? 'SIM' : 'NAO',
          l.luz_interna ?? '',
          l.status_calculado
        ].join(';')
      )
      .join('\n');

    res.setHeader('Content-Type', 'text/csv; charset=utf-8');
    res.setHeader('Content-Disposition', 'attachment; filename="relatorio_cadeia_fria.csv"');
    return res.send('\uFEFF' + cabecalho + linhas);
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

module.exports = router;