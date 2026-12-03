/*
  PASTA: src/pages/
  ARQUIVO: Configuracoes.jsx
  O QUE FAZ: Tela de ajuste dos limites de temperatura, histerese, tempo
  mínimo de excursão e tempo máximo de porta aberta no backend.
*/

import { useState } from 'react';
import api from '../services/api';

export function Configuracoes({ dispositivoId, config, setConfig, onSaved }) {
  const [feedback, setFeedback] = useState({ tipo: '', texto: '' });
  const [salvando, setSalvando] = useState(false);

  async function handleSubmit(e) {
    e.preventDefault();
    setFeedback({ tipo: '', texto: '' });

    const tempMin = Number(config.temp_min);
    const tempMax = Number(config.temp_max);
    const histerese = Number(config.histerese);
    const tempoMinExc = Number(config.tempo_min_excursao_seg);
    const tempoMaxPorta = Number(config.tempo_max_porta_seg);

    if (
      !Number.isFinite(tempMin) ||
      !Number.isFinite(tempMax) ||
      !Number.isFinite(histerese) ||
      !Number.isFinite(tempoMinExc) ||
      !Number.isFinite(tempoMaxPorta)
    ) {
      setFeedback({ tipo: 'erro', texto: 'Preencha todos os campos com valores numéricos válidos.' });
      return;
    }

    if (tempMin >= tempMax) {
      setFeedback({ tipo: 'erro', texto: 'A temperatura mínima deve ser menor que a máxima.' });
      return;
    }

    if (histerese < 0 || histerese >= (tempMax - tempMin) / 2) {
      setFeedback({
        tipo: 'erro',
        texto: 'A histerese deve ser >= 0 e menor que metade da faixa térmica.'
      });
      return;
    }

    if (tempoMinExc < 0 || tempoMaxPorta <= 0) {
      setFeedback({
        tipo: 'erro',
        texto: 'Tempo de excursão deve ser >= 0 e tempo máximo de porta deve ser > 0.'
      });
      return;
    }

    setSalvando(true);
    try {
      await api.put(`/dispositivos/${dispositivoId || 1}/config`, {
        temp_min: tempMin,
        temp_max: tempMax,
        histerese,
        tempo_min_excursao_seg: tempoMinExc,
        tempo_max_porta_seg: tempoMaxPorta
      });
      setFeedback({ tipo: 'sucesso', texto: 'Parâmetros atualizados com sucesso.' });
      onSaved?.();
    } catch (err) {
      setFeedback({
        tipo: 'erro',
        texto: err.response?.data?.erro || 'Erro ao salvar parâmetros.'
      });
    } finally {
      setSalvando(false);
    }
  }

  return (
    <section className="card-panel" style={{ maxWidth: 640 }}>
      <div className="section-head">
        <div>
          <div className="section-title">Parâmetros de monitoramento e alarme</div>
          <div style={{ fontSize: 13, color: 'var(--text-muted)' }}>
            Ajuste os limites térmicos, histerese e tempos de tolerância do dispositivo.
          </div>
        </div>
      </div>

      {feedback.texto &&
        (feedback.tipo === 'erro' ? (
          <div className="error-banner" style={{ marginBottom: 16 }}>
            <span>{feedback.texto}</span>
          </div>
        ) : (
          <div className="alert-chip ok" style={{ marginBottom: 16 }}>
            {feedback.texto}
          </div>
        ))}

      <form onSubmit={handleSubmit} style={{ display: 'flex', flexDirection: 'column', gap: 16 }}>
        <div className="form-grid-2">
          <div>
            <label className="field-label" htmlFor="temp_min">Temperatura mínima (°C)</label>
            <input
              id="temp_min"
              type="number"
              step="0.1"
              className="field-input mono"
              value={config.temp_min}
              onChange={(e) => setConfig({ ...config, temp_min: e.target.value })}
              required
            />
          </div>
          <div>
            <label className="field-label" htmlFor="temp_max">Temperatura máxima (°C)</label>
            <input
              id="temp_max"
              type="number"
              step="0.1"
              className="field-input mono"
              value={config.temp_max}
              onChange={(e) => setConfig({ ...config, temp_max: e.target.value })}
              required
            />
          </div>
        </div>

        <div className="form-grid-3">
          <div>
            <label className="field-label" htmlFor="histerese">Histerese (°C)</label>
            <input
              id="histerese"
              type="number"
              step="0.1"
              min="0"
              className="field-input mono"
              value={config.histerese}
              onChange={(e) => setConfig({ ...config, histerese: e.target.value })}
              required
            />
          </div>
          <div>
            <label className="field-label" htmlFor="t_exc">Tempo excursão (s)</label>
            <input
              id="t_exc"
              type="number"
              min="0"
              className="field-input mono"
              value={config.tempo_min_excursao_seg}
              onChange={(e) => setConfig({ ...config, tempo_min_excursao_seg: e.target.value })}
              required
            />
          </div>
          <div>
            <label className="field-label" htmlFor="t_porta">Tempo máx. porta (s)</label>
            <input
              id="t_porta"
              type="number"
              min="1"
              className="field-input mono"
              value={config.tempo_max_porta_seg}
              onChange={(e) => setConfig({ ...config, tempo_max_porta_seg: e.target.value })}
              required
            />
          </div>
        </div>

        <div style={{ marginTop: 4 }}>
          <button type="submit" className="primary-btn" disabled={salvando}>
            {salvando ? 'Salvando...' : 'Salvar parâmetros'}
          </button>
        </div>
      </form>
    </section>
  );
}
