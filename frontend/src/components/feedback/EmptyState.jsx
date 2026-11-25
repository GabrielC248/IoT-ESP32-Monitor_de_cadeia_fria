/*
  PASTA: src/components/feedback/
  ARQUIVO: EmptyState.jsx
  O QUE FAZ: Mostra uma mensagem limpa e centralizada quando ainda não há
  leituras, aberturas de porta ou excursões registradas no período.
*/

export function EmptyState({ icon, message }) {
  return (
    <div className="empty-state">
      {icon}
      <span>{message}</span>
    </div>
  );
}
