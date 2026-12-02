/*
  PASTA: src/components/
  ARQUIVO: TempChart.jsx
  O QUE FAZ: Desenha a curva de temperatura interna em tempo real com faixa
  segura sombreada, trechos fora da faixa em vermelho-coral, faixas verticais
  de porta aberta e destaque no ponto atual.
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
  ReferenceLine,
  ReferenceDot
} from 'recharts';
import {
  extrairFaixasPortaAberta,
  calcularDominioY,
  calcularStopsGradiente
} from '../utils/coldChain';
import { EmptyState } from './feedback/EmptyState';
import { Icon } from './Icons';

function CustomTooltip({ active, payload, label }) {
  if (!active || !payload || !payload.length) return null;
  const item = payload[0].payload;
  return (
    <div className="chart-tooltip">
      <div className="chart-tooltip-time mono">{label}</div>
      <div className="chart-tooltip-temp mono">{Number(item.temp_interna).toFixed(2)} °C</div>
      <div style={{ color: 'var(--text-muted)', marginTop: 2 }}>
        Porta: {item.porta_aberta ? 'Aberta' : 'Fechada'}
      </div>
    </div>
  );
}

export function TempChart({ leituras, tempMin, tempMax }) {
  const faixasPorta = useMemo(() => extrairFaixasPortaAberta(leituras), [leituras]);
  const yDomain = useMemo(() => calcularDominioY(leituras, tempMin, tempMax), [leituras, tempMin, tempMax]);
  const { topStop, botStop } = useMemo(
    () => calcularStopsGradiente(yDomain, tempMin, tempMax),
    [yDomain, tempMin, tempMax]
  );

  const ultimoPonto = leituras.length ? leituras[leituras.length - 1] : null;
  const foraDaFaixa =
    ultimoPonto && (ultimoPonto.temp_interna > tempMax || ultimoPonto.temp_interna < tempMin);

  return (
    <section className="card-panel">
      <div className="section-header">
        <div className="section-title">Curva de temperatura interna</div>
        <div className="legend-row">
          <span className="legend-item">
            <span
              className="legend-swatch"
              style={{ background: 'var(--safe-band)', border: '1px solid var(--safe)' }}
            />
            Faixa {tempMin}–{tempMax} °C
          </span>
          <span className="legend-item">
            <span className="legend-swatch" style={{ background: 'var(--door-band)' }} />
            Porta aberta
          </span>
          <span className="legend-item">
            <span className="legend-swatch" style={{ background: 'var(--alert)' }} />
            Fora da faixa
          </span>
        </div>
      </div>

      {leituras.length === 0 ? (
        <EmptyState
          icon={<Icon.Thermometer size={22} />}
          message="Aguardando primeiras leituras do dispositivo para traçar a curva."
        />
      ) : (
        <div style={{ width: '100%', height: 300 }}>
          <ResponsiveContainer width="100%" height="100%">
            <AreaChart data={leituras} margin={{ top: 14, right: 48, left: -12, bottom: 0 }}>
              <defs>
                <linearGradient id="tempStrokeGrad" x1="0" y1="0" x2="0" y2="1">
                  <stop offset={0} stopColor="var(--alert)" />
                  <stop offset={topStop} stopColor="var(--alert)" />
                  <stop offset={topStop} stopColor="var(--accent)" />
                  <stop offset={botStop} stopColor="var(--accent)" />
                  <stop offset={botStop} stopColor="var(--alert)" />
                  <stop offset={1} stopColor="var(--alert)" />
                </linearGradient>
                <linearGradient id="tempFillGrad" x1="0" y1="0" x2="0" y2="1">
                  <stop offset="5%" stopColor="var(--accent)" stopOpacity={0.18} />
                  <stop offset="95%" stopColor="var(--accent)" stopOpacity={0.0} />
                </linearGradient>
              </defs>

              <CartesianGrid vertical={false} stroke="var(--border)" strokeOpacity={0.6} />
              <XAxis
                dataKey="hora"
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
              <Tooltip content={<CustomTooltip />} />

              <ReferenceArea y1={tempMin} y2={tempMax} fill="var(--safe-band)" ifOverflow="extendDomain" />

              {faixasPorta.map((b, i) => (
                <ReferenceArea key={i} x1={b.x1} x2={b.x2} fill="var(--door-band)" />
              ))}

              <ReferenceLine y={tempMax} stroke="var(--border-strong)" strokeDasharray="3 3" />
              <ReferenceLine y={tempMin} stroke="var(--border-strong)" strokeDasharray="3 3" />

              <Area
                type="monotone"
                dataKey="temp_interna"
                stroke="url(#tempStrokeGrad)"
                strokeWidth={2.2}
                fill="url(#tempFillGrad)"
                dot={false}
                activeDot={{ r: 4, fill: 'var(--accent)', stroke: 'var(--surface)', strokeWidth: 2 }}
                isAnimationActive={false}
              />

              {ultimoPonto && (
                <ReferenceDot
                  x={ultimoPonto.hora}
                  y={ultimoPonto.temp_interna}
                  r={5}
                  fill={foraDaFaixa ? 'var(--alert)' : 'var(--accent)'}
                  stroke="var(--surface)"
                  strokeWidth={2}
                  label={{
                    value: `${ultimoPonto.temp_interna.toFixed(1)}°`,
                    position: 'right',
                    fill: foraDaFaixa ? 'var(--alert)' : 'var(--text)',
                    fontSize: 12,
                    fontFamily: 'var(--font-mono)',
                    fontWeight: 600
                  }}
                />
              )}
            </AreaChart>
          </ResponsiveContainer>
        </div>
      )}
    </section>
  );
}
