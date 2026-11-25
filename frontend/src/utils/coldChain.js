/*
  PASTA: src/utils/
  ARQUIVO: coldChain.js
  O QUE FAZ: Concentra os cálculos da cadeia fria usados pelo painel:
  tendência recente da temperatura, faixas de porta aberta e escala do eixo Y.
*/

export function calcularTendencia(leituras) {
  if (!leituras || leituras.length < 3) {
    return { dir: 'estavel', label: 'Estável' };
  }
  const atual = leituras[leituras.length - 1].temp_interna;
  const anterior = leituras[leituras.length - 3].temp_interna;
  const diff = atual - anterior;

  if (diff > 0.15) return { dir: 'subindo', label: `+${diff.toFixed(1)} °C` };
  if (diff < -0.15) return { dir: 'descendo', label: `${diff.toFixed(1)} °C` };
  return { dir: 'estavel', label: 'Estável' };
}

export function extrairFaixasPortaAberta(leituras) {
  if (!leituras || leituras.length === 0) return [];
  const bandas = [];
  let inicio = null;

  leituras.forEach((l, idx) => {
    if (l.porta_aberta && inicio === null) {
      inicio = l.hora;
    } else if (!l.porta_aberta && inicio !== null) {
      bandas.push({ x1: inicio, x2: leituras[idx - 1].hora });
      inicio = null;
    }
  });

  if (inicio !== null) {
    bandas.push({ x1: inicio, x2: leituras[leituras.length - 1].hora });
  }
  return bandas;
}

export function calcularDominioY(leituras, tempMin, tempMax) {
  if (!leituras || leituras.length === 0) return [0, 15];
  const temps = leituras.map((l) => l.temp_interna);
  const minVal = Math.min(...temps, tempMin - 2, 0);
  const maxVal = Math.max(...temps, tempMax + 4, 14);
  return [Math.floor(minVal), Math.ceil(maxVal)];
}
