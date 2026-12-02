/*
  PASTA: src/pages/
  ARQUIVO: Configuracoes.jsx
  O QUE FAZ: Tela de ajuste dos limites de temperatura, histerese, tempo
  mínimo de excursão e tempo máximo de porta aberta no backend.
*/

import { useState } from 'react';
import api from '../services/api';

export function Configuracoes({ dispositivoId, config, setConfig, onSaved }) {
  const [msg, setMsg] = useState('');

  async function handleSubmit(e) {
    e.preventDefault();
    setMsg('');
    try {
      await api.put(`/dispositivos/${dispositivoId || 1}/config`, {
        temp_min: Number(config.temp_min),
        temp_max: Number(config.temp_max),
        histerese: Number(config.histerese),
        tempo_min_excursao_seg: Number(config.tempo_min_excursao_seg),
        tempo_max_porta_seg: Number(config.tempo_max_porta_seg)
      });
      setMsg('Parâmetros atualizados.');
      onSaved?.();
    } catch {
      setMsg('Erro ao salvar parâmetros.');
    }
  }

  return (
    <section className="card-panel" style={{ maxWidth: 640 }}>
      <div className="section-header">
        <div>
          <div className="section-title">Parâmetros de monitoramento e alarme</div>
          <div style={{ fontSize: 13, color: 'var(--text-muted)' }}>
            Ajuste os limites térmicos, histerese e tempos de tolerância do dispositivo.
          </div>
        </div>
      </div>

      {msg && (
        <div
          style={{
            padding: '10px 14px',
            borderRadius: 'var(--radius-sm)',
            background: 'var(--accent-soft)',
            color: 'var(--accent)',
            fontSize: 13,
            fontWeight: 500,
            marginBottom: 16
          }}
        >
          {msg}
        </div>
      )}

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
              className="field-input mono"
              value={config.histerese}
              onChange={(e) => setConfig({ ...config, histerese: e.target.value })}
            />
          </div>
          <div>
            <label className="field-label" htmlFor="t_exc">Tempo excursão (s)</label>
            <input
              id="t_exc"
              type="number"
              className="field-input mono"
              value={config.tempo_min_excursao_seg}
              onChange={(e) => setConfig({ ...config, tempo_min_excursao_seg: e.target.value })}
            />
          </div>
          <div>
            <label className="field-label" htmlFor="t_porta">Tempo máx. porta (s)</label>
            <input
              id="t_porta"
              type="number"
              className="field-input mono"
              value={config.tempo_max_porta_seg}
              onChange={(e) => setConfig({ ...config, tempo_max_porta_seg: e.target.value })}
            />
          </div>
        </div>

        <div style={{ marginTop: 4 }}>
          <button type="submit" className="primary-btn">
            Salvar parâmetros
          </button>
        </div>
      </form>
    </section>
  );
}
