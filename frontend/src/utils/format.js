/*
  PASTA: src/utils/
  ARQUIVO: format.js
  O QUE FAZ: Formata datas e horários vindos do banco de dados para
  o padrão legível do Brasil (hora exata no gráfico e data/hora nas listas).
*/

export function formatarHora(dataStr) {
  if (!dataStr) return '--:--:--';
  return new Date(dataStr).toLocaleTimeString('pt-BR');
}

export function formatarDataHora(dataStr) {
  if (!dataStr) return '--';
  return new Date(dataStr).toLocaleString('pt-BR', {
    day: '2-digit',
    month: '2-digit',
    hour: '2-digit',
    minute: '2-digit',
    second: '2-digit'
  });
}
