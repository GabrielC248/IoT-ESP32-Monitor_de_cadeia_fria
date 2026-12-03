/*
  PASTA: src/pages/
  ARQUIVO: Dashboard.jsx
  O QUE FAZ: Tela principal didática e direta em duas colunas.
  Esquerda: temperatura interna em destaque, faixa segura, sensores internos reais e quadro de estado/alertas.
  Direita: gráfico de temperatura em tempo real e tabela simples de aberturas da porta.
*/

import { useMemo } from 'react';
import {
  ResponsiveContainer,
  AreaChart,
  Area,
  XAxis,
  YAxis,
  CartesianGrid,
  Tooltip,
  ReferenceArea,
  ReferenceLine
} from 'recharts';
import {
  calcularTendencia,
  extrairFaixasPortaAberta,
  calcularDominioY
} from '../utils/coldChain';
import { formatarHora, formatarDataHora } from '../utils/format';
import { Skeleton } from '../components/feedback/Skeleton';
import { EmptyState } from '../components/feedback/EmptyState';
import { Icon } from '../components/Icons';

const ADC_MAX_12BIT = 4095;
const OFFLINE_THRESHOLD_SEG = 120;

function formatarTempoDecorrido(segundos) {
  if (segundos == null) return '';
  if (segundos < 60) return `há ${segundos}s`;
  const min = Math.floor(segundos / 60);
  if (min < 60) return `há ${min} min`;
  const horas = Math.floor(min / 60);
  return `há ${horas}h ${min % 60}min`;
}

function CustomTooltip({ active, payload, label, luzThreshold }) {
  if (!active || !payload || !payload.length) return null;
  const item = payload[0].payload;
  const luzRaw = item.luz_interna != null ? Math.round(Number(item.luz_interna)) : null;
  const luzClara = luzRaw !== null && luzRaw > luzThreshold;
  return (
    <div className="chart-tooltip">
      <div className="mono" style={{ color: 'var(--text-muted)', marginBottom: 2 }}>{label}</div>
      <div className="mono" style={{ fontWeight: 700, fontSize: 14 }}>
        {Number(item.temp_interna).toFixed(2)} °C
      </div>
      {item.umidade_interna != null && (
        <div className="mono" style={{ color: 'var(--text-muted)', marginTop: 2 }}>
          Umidade: {Number(item.umidade_interna).toFixed(1)}%
        </div>
      )}
      <div style={{ color: 'var(--text-muted)', marginTop: 2 }}>
        Porta: {item.porta_aberta ? 'Aberta' : 'Fechada'}
        {luzRaw !== null && ` · Luz: ${luzClara ? 'Claro' : 'Escuro'} (${luzRaw})`}
      </div>
    </div>
  );
}

export function Dashboard({
  dispositivo,
  ultimaLeitura,
  statusAtual,
  luzThreshold = 800,
  leituras,
  eventosPorta,
  config,
  carregando,
  segundosDesdeUltima
}) {
  const tempMin = dispositivo?.temp_min ?? config.temp_min ?? 2;
  const tempMax = dispositivo?.temp_max ?? config.temp_max ?? 8;
  const tempoMaxPorta = dispositivo?.tempo_max_porta_seg ?? config.tempo_max_porta_seg ?? 15;

  const tendencia = useMemo(() => calcularTendencia(leituras), [leituras]);
  const faixasPorta = useMemo(() => extrairFaixasPortaAberta(leituras), [leituras]);
  const yDomain = useMemo(
    () => calcularDominioY(leituras, tempMin, tempMax),
    [leituras, tempMin, tempMax]
  );

  const foraDaFaixa =
    ultimaLeitura &&
    (ultimaLeitura.temp_interna > tempMax || ultimaLeitura.temp_interna < tempMin);

  const portaAbertaAgora = Boolean(ultimaLeitura?.porta_aberta);
  const luzRawAtual =
    ultimaLeitura?.luz_interna != null ? Math.round(Number(ultimaLeitura.luz_interna)) : null;
  const luzDetectadaAgora = luzRawAtual !== null && luzRawAtual > luzThreshold;
  const luzPercentual =
    luzRawAtual !== null
      ? Math.min(100, Math.max(0, Math.round((luzRawAtual / ADC_MAX_12BIT) * 100)))
      : null;

  const dispositivoOffline =
    segundosDesdeUltima !== null && segundosDesdeUltima > OFFLINE_THRESHOLD_SEG;

  const limiteAnomalia = tempoMaxPorta;

  return (
    <div className="dashboard-split">
      {/* Coluna esquerda: leitura principal, sensores e estado/alertas */}
      <div className="col-left">
        {carregando ? (
          <Skeleton height={310} />
        ) : (
          <section className="card-panel">
            <div className="device-name">
              {dispositivo?.nome || 'Caixa Térmica 01'}
            </div>

            <div className={`hero-temp ${foraDaFaixa ? 'alert' : ''}`}>
              {ultimaLeitura ? `${ultimaLeitura.temp_interna.toFixed(2)} °C` : '--.-- °C'}
            </div>

            <div
              className={`status-pill ${
                dispositivoOffline
                  ? 'warn'
                  : statusAtual === 'EXCURSAO'
                  ? 'alert'
                  : statusAtual === 'ATENCAO'
                  ? 'warn'
                  : 'ok'
              }`}
            >
              <span>
                {dispositivoOffline
                  ? `Sem sinal ${formatarTempoDecorrido(segundosDesdeUltima)}`
                  : statusAtual === 'EXCURSAO'
                  ? `Crítico · fora da faixa de ${tempMin} °C a ${tempMax} °C`
                  : statusAtual === 'ATENCAO'
                  ? `Atenção · faixa ${tempMin} °C a ${tempMax} °C`
                  : `Normal · faixa ${tempMin} °C a ${tempMax} °C`}
              </span>
            </div>

            <div style={{ fontSize: 12, color: 'var(--text-faint)', marginTop: 8 }} className="mono">
              {ultimaLeitura
                ? `Última leitura: ${formatarHora(ultimaLeitura.lido_em)} (${formatarTempoDecorrido(segundosDesdeUltima)})`
                : 'Aguardando leitura'}
            </div>

            <div className="sensor-rows">
              <div className="sensor-item">
                <span className="sensor-label">
                  <Icon.Droplets size={16} />
                  Umidade interna
                </span>
                <span className="sensor-val mono">
                  {ultimaLeitura?.umidade_interna != null
                    ? `${Number(ultimaLeitura.umidade_interna).toFixed(1)}%`
                    : '--'}
                </span>
              </div>

              <div className="sensor-item">
                <span className="sensor-label">
                  <Icon.Door size={16} />
                  Porta
                </span>
                <span className="sensor-val">
                  {ultimaLeitura ? (
                    <>
                      <span className={`dot ${portaAbertaAgora ? 'alert' : 'ok'}`} />
                      {portaAbertaAgora ? 'Aberta' : 'Fechada'}
                    </>
                  ) : (
                    '--'
                  )}
                </span>
              </div>

              <div className="sensor-item">
                <span className="sensor-label">
                  <Icon.Sun size={16} />
                  Luz interna (LDR)
                </span>
                <span className="sensor-val mono">
                  {luzRawAtual !== null ? (
                    <>
                      {luzDetectadaAgora ? 'Claro' : 'Escuro'}
                      {luzPercentual !== null && (
                        <span style={{ color: 'var(--text-muted)', fontWeight: 400 }}>
                          {' '}· {luzPercentual}% ({luzRawAtual})
                        </span>
                      )}
                    </>
                  ) : (
                    '--'
                  )}
                </span>
              </div>

              <div className="sensor-item">
                <span className="sensor-label">
                  {tendencia.dir === 'subindo' && <Icon.TrendingUp size={16} />}
                  {tendencia.dir === 'descendo' && <Icon.TrendingDown size={16} />}
                  {tendencia.dir === 'estavel' && <Icon.Minus size={16} />}
                  Tendência
                </span>
                <span className="sensor-val mono">{tendencia.label}</span>
              </div>
            </div>
          </section>
        )}

        <section className={`alert-box ${statusAtual === 'EXCURSAO' || dispositivoOffline ? 'is-alert' : ''}`}>
          <div className="alert-box-title">Estado do monitoramento</div>

          {dispositivoOffline && (
            <div className="alert-chip warn">
              Dispositivo sem enviar leituras {formatarTempoDecorrido(segundosDesdeUltima)} — verifique alimentação ou Wi-Fi do ESP32.
            </div>
          )}

          {statusAtual === 'EXCURSAO' ? (
            <div className="alert-chip alert">
              Excursão ativa: temperatura fora da faixa ({tempMin} °C a {tempMax} °C) ou porta aberta além do limite.
            </div>
          ) : portaAbertaAgora ? (
            <div className="alert-chip warn">
              Porta aberta no momento — acompanhe o fechamento para evitar aquecimento.
            </div>
          ) : luzDetectadaAgora ? (
            <div className="alert-chip warn">
              Luminosidade detectada (LDR: {luzRawAtual}) com a porta fechada — verifique a vedação da caixa térmica.
            </div>
          ) : !dispositivoOffline ? (
            <div className="alert-chip ok">
              Sem excursões ativas · temperatura, umidade e vedação dentro do esperado.
            </div>
          ) : null}
        </section>
      </div>

      {/* Coluna direita: gráfico limpo e tabela simples de aberturas da porta */}
      <div className="col-right">
        <section className="card-panel">
          <div className="section-head">
            <div>
              <div className="section-title">Histórico de temperatura interna</div>
              <div className="section-sub">Faixa segura: {tempMin} °C a {tempMax} °C</div>
            </div>
            <div className="legend-row">
              <span className="legend-item">
                <span
                  className="legend-box"
                  style={{ background: 'var(--safe-band)', border: '1px solid var(--safe)' }}
                />
                Faixa segura
              </span>
              <span className="legend-item">
                <span className="legend-box" style={{ background: 'var(--door-band)' }} />
                Porta aberta
              </span>
            </div>
          </div>

          {leituras.length === 0 ? (
            <EmptyState
              icon={<Icon.Thermometer size={20} />}
              message="Aguardando leituras do dispositivo para exibir o gráfico."
            />
          ) : (
            <div style={{ width: '100%', height: 270 }}>
              <ResponsiveContainer width="100%" height="100%">
                <AreaChart data={leituras} margin={{ top: 10, right: 16, left: -14, bottom: 0 }}>
                  <defs>
                    <linearGradient id="cleanFill" x1="0" y1="0" x2="0" y2="1">
                      <stop offset="5%" stopColor="var(--accent)" stopOpacity={0.18} />
                      <stop offset="95%" stopColor="var(--accent)" stopOpacity={0.0} />
                    </linearGradient>
                  </defs>

                  <CartesianGrid vertical={false} stroke="var(--border)" strokeDasharray="3 3" />
                  <XAxis
                    dataKey="hora"
                    interval="preserveStartEnd"
                    minTickGap={45}
                    tick={{ fontSize: 11, fill: 'var(--text-faint)', fontFamily: 'var(--font-mono)' }}
                    axisLine={{ stroke: 'var(--border)' }}
                    tickLine={false}
                  />
                  <YAxis
                    domain={yDomain}
                    unit="°"
                    tick={{ fontSize: 11, fill: 'var(--text-faint)', fontFamily: 'var(--font-mono)' }}
                    axisLine={false}
                    tickLine={false}
                  />
                  <Tooltip content={<CustomTooltip luzThreshold={luzThreshold} />} />

                  <ReferenceArea y1={tempMin} y2={tempMax} fill="var(--safe-band)" ifOverflow="extendDomain" />

                  {faixasPorta.map((b, i) => (
                    <ReferenceArea key={i} x1={b.x1} x2={b.x2} fill="var(--door-band)" />
                  ))}

                  <ReferenceLine y={tempMax} stroke="var(--safe)" strokeDasharray="4 4" strokeOpacity={0.75} />
                  <ReferenceLine y={tempMin} stroke="var(--safe)" strokeDasharray="4 4" strokeOpacity={0.75} />

                  <Area
                    type="monotone"
                    dataKey="temp_interna"
                    stroke="var(--accent)"
                    strokeWidth={2.2}
                    fill="url(#cleanFill)"
                    dot={false}
                    activeDot={{ r: 4, fill: 'var(--accent)' }}
                    isAnimationActive={false}
                  />
                </AreaChart>
              </ResponsiveContainer>
            </div>
          )}
        </section>

        <section className="card-panel">
          <div className="section-head">
            <div className="section-title">Aberturas da porta</div>
            <div className="section-sub">Limite de referência: {limiteAnomalia}s</div>
          </div>

          {eventosPorta.length === 0 ? (
            <EmptyState
              icon={<Icon.Door size={20} />}
              message="Nenhuma abertura de porta registrada até o momento."
            />
          ) : (
            <div style={{ overflowX: 'auto' }}>
              <table className="clean-table">
                <thead>
                  <tr>
                    <th>Aberta em</th>
                    <th>Fechada em</th>
                    <th>Duração</th>
                    <th>Status</th>
                  </tr>
                </thead>
                <tbody>
                  {eventosPorta.slice(0, 8).map((ev) => {
                    const dur = ev.duracao_seg ?? 0;
                    const anomalia = dur > limiteAnomalia;
                    return (
                      <tr key={ev.id}>
                        <td className="mono">{formatarDataHora(ev.aberta_em)}</td>
                        <td className="mono" style={{ color: 'var(--text-muted)' }}>
                          {ev.fechada_em ? formatarDataHora(ev.fechada_em) : 'Aberta'}
                        </td>
                        <td className="mono" style={{ fontWeight: 600 }}>
                          {ev.duracao_seg != null ? `${ev.duracao_seg}s` : '--'}
                        </td>
                        <td>
                          {!ev.fechada_em ? (
                            <span className="badge-tag badge-alert">Em aberto</span>
                          ) : anomalia ? (
                            <span className="badge-tag badge-alert">Acima do limite</span>
                          ) : (
                            <span className="badge-tag badge-neutral">Normal</span>
                          )}
                        </td>
                      </tr>
                    );
                  })}
                </tbody>
              </table>
            </div>
          )}
        </section>
      </div>
    </div>
  );
}
