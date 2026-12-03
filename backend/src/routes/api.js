const express = require('express');
const { Op } = require('sequelize');
const { Dispositivo, Leitura, EventoPorta, Excursao } = require('../models');
const { autenticarUsuario, autenticarDispositivo } = require('../middlewares/auth');

const router = express.Router();

// Limiar de luminosidade alinhado ao ADC de 12 bits do ESP32-S3 (0..4095) e CONFIG_LDR_THRESHOLD_RAW
const LUZ_THRESHOLD_RAW = Number(process.env.LDR_THRESHOLD_RAW) || 800;

// Controle em memória do tempo fora da faixa por dispositivo
const estadoTemp = {};

// Resolve o dispositivo alvo (query ?dispositivo_id=X ou primeiro dispositivo cadastrado)
async function resolverDispositivoId(req) {
  if (req.query.dispositivo_id) {
    const parsed = Number(req.query.dispositivo_id);
    if (Number.isInteger(parsed) && parsed > 0) return parsed;
  }
  const dispositivo = await Dispositivo.findOne({ order: [['id', 'ASC']] });
  return dispositivo ? dispositivo.id : null;
}

// ROTA DO ESP32: Receber leituras (protegida por x-api-key)
router.post('/leituras', autenticarDispositivo, async (req, res) => {
  try {
    const disp = req.dispositivo;
    const {
      temp_interna,
      umidade_interna = null,
      porta_aberta = false,
      luz_interna = null,
      alarme_local = false
    } = req.body;

    const tempVal = Number(temp_interna);
    if (temp_interna === undefined || temp_interna === null || !Number.isFinite(tempVal)) {
      return res.status(400).json({ erro: 'temp_interna é obrigatória e deve ser um número válido' });
    }

    const umidadeVal =
      umidade_interna === null || umidade_interna === undefined ? null : Number(umidade_interna);
    if (umidadeVal !== null && !Number.isFinite(umidadeVal)) {
      return res.status(400).json({ erro: 'umidade_interna deve ser um número válido' });
    }

    const luzVal =
      luz_interna === null || luz_interna === undefined ? null : Number(luz_interna);
    if (luzVal !== null && !Number.isFinite(luzVal)) {
      return res.status(400).json({ erro: 'luz_interna deve ser um número válido' });
    }

    const agora = new Date();
    const porta = Boolean(porta_aberta);
    const luzDetectada = luzVal !== null && luzVal > LUZ_THRESHOLD_RAW;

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

    const foraAlta = tempVal > disp.temp_max;
    const foraBaixa = tempVal < disp.temp_min;
    const dentroFaixa = !foraAlta && !foraBaixa;
    const dentroComHisterese =
      tempVal <= disp.temp_max - disp.histerese &&
      tempVal >= disp.temp_min + disp.histerese;

    let statusCalculado = 'CONFORME';

    if (excursaoAtiva) {
      // Excursão de PORTA_ABERTA encerra ao fechar a porta se a temperatura estiver dentro da faixa normal;
      // Excursões térmicas exigem retorno dentro da margem de histerese + porta fechada.
      const podeEncerrar =
        excursaoAtiva.tipo === 'PORTA_ABERTA'
          ? !porta && dentroFaixa
          : dentroComHisterese && !porta;

      if (podeEncerrar) {
        const duracao = Math.round((agora - new Date(excursaoAtiva.inicio)) / 1000);
        await excursaoAtiva.update({ fim: agora, duracao_seg: duracao, ativa: false });
        estadoTemp[disp.id] = null;
        statusCalculado = 'CONFORME';
      } else {
        await excursaoAtiva.update({
          temp_max: Math.max(excursaoAtiva.temp_max ?? tempVal, tempVal),
          temp_min: Math.min(excursaoAtiva.temp_min ?? tempVal, tempVal),
          duracao_seg: Math.round((agora - new Date(excursaoAtiva.inicio)) / 1000)
        });
        statusCalculado = 'EXCURSAO';
      }
    } else {
      const portaTempoExcedido =
        porta &&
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
            temp_max: tempVal,
            temp_min: tempVal,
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
          temp_max: tempVal,
          temp_min: tempVal,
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
      temp_interna: tempVal,
      umidade_interna: umidadeVal,
      porta_aberta: porta,
      luz_interna: luzVal,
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
    const dispositivoId = await resolverDispositivoId(req);
    if (!dispositivoId) return res.status(404).json({ erro: 'Nenhum dispositivo cadastrado' });

    const dispositivo = await Dispositivo.findByPk(dispositivoId);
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
      excursaoAtiva,
      luzThreshold: LUZ_THRESHOLD_RAW
    });
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Listar leituras (últimas 60 ou por período ?inicio=...&fim=...)
router.get('/leituras', autenticarUsuario, async (req, res) => {
  try {
    const dispositivoId = await resolverDispositivoId(req);
    if (!dispositivoId) return res.json([]);

    const { inicio, fim, limite = 60 } = req.query;
    const where = { dispositivo_id: dispositivoId };
    if (inicio || fim) {
      where.lido_em = {};
      if (inicio) where.lido_em[Op.gte] = new Date(inicio);
      if (fim) where.lido_em[Op.lte] = new Date(fim);
    }

    const parsedLimit = Math.min(Math.max(Number(limite) || 60, 1), 2000);
    const leituras = await Leitura.findAll({
      where,
      order: [['lido_em', 'DESC']],
      limit: inicio || fim ? 2000 : parsedLimit
    });

    return res.json(leituras.reverse());
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Listar excursões
router.get('/excursoes', autenticarUsuario, async (req, res) => {
  try {
    const dispositivoId = await resolverDispositivoId(req);
    if (!dispositivoId) return res.json([]);

    const { inicio, fim } = req.query;
    const where = { dispositivo_id: dispositivoId };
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
    const dispositivoId = await resolverDispositivoId(req);
    if (!dispositivoId) return res.json([]);

    const eventos = await EventoPorta.findAll({
      where: { dispositivo_id: dispositivoId },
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

    const tempMin = req.body.temp_min !== undefined ? Number(req.body.temp_min) : dispositivo.temp_min;
    const tempMax = req.body.temp_max !== undefined ? Number(req.body.temp_max) : dispositivo.temp_max;
    const histerese = req.body.histerese !== undefined ? Number(req.body.histerese) : dispositivo.histerese;
    const tempoMinExc =
      req.body.tempo_min_excursao_seg !== undefined
        ? Number(req.body.tempo_min_excursao_seg)
        : dispositivo.tempo_min_excursao_seg;
    const tempoMaxPorta =
      req.body.tempo_max_porta_seg !== undefined
        ? Number(req.body.tempo_max_porta_seg)
        : dispositivo.tempo_max_porta_seg;

    if (
      !Number.isFinite(tempMin) ||
      !Number.isFinite(tempMax) ||
      !Number.isFinite(histerese) ||
      !Number.isFinite(tempoMinExc) ||
      !Number.isFinite(tempoMaxPorta)
    ) {
      return res.status(400).json({ erro: 'Todos os parâmetros devem ser números válidos' });
    }

    if (tempMin >= tempMax) {
      return res.status(400).json({ erro: 'Temperatura mínima deve ser menor que a temperatura máxima' });
    }

    if (histerese < 0 || histerese >= (tempMax - tempMin) / 2) {
      return res.status(400).json({
        erro: 'Histerese deve ser >= 0 e menor que metade da faixa térmica'
      });
    }

    if (tempoMinExc < 0 || tempoMaxPorta <= 0) {
      return res.status(400).json({
        erro: 'Tempo de excursão deve ser >= 0 e tempo máximo de porta deve ser > 0'
      });
    }

    await dispositivo.update({
      temp_min: tempMin,
      temp_max: tempMax,
      histerese,
      tempo_min_excursao_seg: Math.round(tempoMinExc),
      tempo_max_porta_seg: Math.round(tempoMaxPorta)
    });

    return res.json(dispositivo);
  } catch (err) {
    return res.status(500).json({ erro: err.message });
  }
});

// Exportar relatório em CSV
router.get('/relatorios/csv', autenticarUsuario, async (req, res) => {
  try {
    const dispositivoId = await resolverDispositivoId(req);
    const { inicio, fim } = req.query;
    const where = dispositivoId ? { dispositivo_id: dispositivoId } : {};
    if (inicio || fim) {
      where.lido_em = {};
      if (inicio) where.lido_em[Op.gte] = new Date(inicio);
      if (fim) where.lido_em[Op.lte] = new Date(fim);
    }

    const leituras = await Leitura.findAll({ where, order: [['lido_em', 'ASC']] });
    const cabecalho = 'Data_Hora;Temp_Interna_C;Umidade_Interna_%;Porta_Aberta;Luz_Interna_ADC;Status\n';
    const linhas = leituras
      .map((l) =>
        [
          new Date(l.lido_em).toLocaleString('pt-BR'),
          l.temp_interna,
          l.umidade_interna ?? '',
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
