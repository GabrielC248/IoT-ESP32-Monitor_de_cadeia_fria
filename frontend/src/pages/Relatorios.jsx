/*
  PASTA: src/pages/
  ARQUIVO: Relatorios.jsx
  O QUE FAZ: Tela de histórico de excursões térmicas com filtro por período
  (aplicado tanto na tabela quanto na exportação CSV).
*/

import { useState, useMemo } from 'react';
import api from '../services/api';
import { formatarDataHora } from '../utils/format';
import { EmptyState } from '../components/feedback/EmptyState';
import { Icon } from '../components/Icons';

export function Relatorios({ excursoes }) {
  const [filtroInicio, setFiltroInicio] = useState('');
  const [filtroFim, setFiltroFim] = useState('');
  const [erroExportacao, setErroExportacao] = useState('');

  const excursoesFiltradas = useMemo(() => {
    const inicioMs = filtroInicio ? new Date(filtroInicio).getTime() : null;
    const fimMs = filtroFim ? new Date(filtroFim).getTime() : null;

    return excursoes.filter((ex) => {
      const exMs = new Date(ex.inicio).getTime();
      if (inicioMs !== null && !Number.isNaN(inicioMs) && exMs < inicioMs) return false;
      if (fimMs !== null && !Number.isNaN(fimMs) && exMs > fimMs) return false;
      return true;
    });
  }, [excursoes, filtroInicio, filtroFim]);

  async function exportarCSV() {
    setErroExportacao('');
    if (filtroInicio && filtroFim && new Date(filtroInicio) > new Date(filtroFim)) {
      setErroExportacao('A data inicial não pode ser posterior à data final.');
      return;
    }
    try {
      const params = new URLSearchParams();
      if (filtroInicio) params.append('inicio', new Date(filtroInicio).toISOString());
      if (filtroFim) params.append('fim', new Date(filtroFim).toISOString());

      const response = await api.get(`/relatorios/csv?${params.toString()}`, {
        responseType: 'blob'
      });
      const url = window.URL.createObjectURL(new Blob([response.data]));
      const link = document.createElement('a');
      link.href = url;
      link.setAttribute('download', 'relatorio_cadeia_fria.csv');
      document.body.appendChild(link);
      link.click();
      link.remove();
      window.URL.revokeObjectURL(url);
    } catch {
      setErroExportacao('Não foi possível exportar o CSV agora.');
    }
  }

  return (
    <section className="card-panel">
      <div className="section-head">
        <div>
          <div className="section-title">Histórico de excursões e exportação</div>
          <div className="section-sub">
            Filtre o período desejado para consultar as excursões e gerar o relatório em CSV.
          </div>
        </div>
        <div style={{ display: 'flex', gap: 8, alignItems: 'center' }}>
          {(filtroInicio || filtroFim) && (
            <button
              type="button"
              className="ghost-btn"
              onClick={() => {
                setFiltroInicio('');
                setFiltroFim('');
                setErroExportacao('');
              }}
            >
              Limpar filtro
            </button>
          )}
          <button type="button" className="primary-btn" onClick={exportarCSV}>
            <Icon.Download size={15} />
            Exportar CSV
          </button>
        </div>
      </div>

      {erroExportacao && (
        <div className="error-banner" style={{ marginBottom: 16 }}>
          <span>{erroExportacao}</span>
        </div>
      )}

      <div className="form-grid-2" style={{ marginBottom: 20, maxWidth: 560 }}>
        <div>
          <label className="field-label" htmlFor="inicio">Início (opcional)</label>
          <input
            id="inicio"
            type="datetime-local"
            className="field-input mono"
            value={filtroInicio}
            onChange={(e) => setFiltroInicio(e.target.value)}
          />
        </div>
        <div>
          <label className="field-label" htmlFor="fim">Fim (opcional)</label>
          <input
            id="fim"
            type="datetime-local"
            className="field-input mono"
            value={filtroFim}
            onChange={(e) => setFiltroFim(e.target.value)}
          />
        </div>
      </div>

      {excursoesFiltradas.length === 0 ? (
        <EmptyState message="Nenhuma excursão registrada no período selecionado." />
      ) : (
        <div style={{ overflowX: 'auto' }}>
          <table className="clean-table">
            <thead>
              <tr>
                <th>Tipo</th>
                <th>Início</th>
                <th>Fim</th>
                <th>Mín / Máx</th>
                <th>Duração</th>
                <th>Situação</th>
              </tr>
            </thead>
            <tbody>
              {excursoesFiltradas.map((ex) => (
                <tr key={ex.id}>
                  <td style={{ fontWeight: 600 }}>{ex.tipo.replaceAll('_', ' ')}</td>
                  <td className="mono">{formatarDataHora(ex.inicio)}</td>
                  <td className="mono">{ex.fim ? formatarDataHora(ex.fim) : '--'}</td>
                  <td className="mono">
                    {ex.temp_min != null ? `${Number(ex.temp_min).toFixed(1)} °C` : '--'} /{' '}
                    {ex.temp_max != null ? `${Number(ex.temp_max).toFixed(1)} °C` : '--'}
                  </td>
                  <td className="mono">{ex.duracao_seg ?? 0}s</td>
                  <td>
                    {ex.ativa ? (
                      <span className="badge-tag badge-alert">Ativa</span>
                    ) : (
                      <span className="badge-tag badge-neutral">Encerrada</span>
                    )}
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      )}
    </section>
  );
}
