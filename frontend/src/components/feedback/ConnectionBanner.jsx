/*
  PASTA: src/components/feedback/
  ARQUIVO: ConnectionBanner.jsx
  O QUE FAZ: Avisa quando a comunicação com o backend ou dispositivo falha,
  com botão para tentar reconectar imediatamente.
*/

export function ConnectionBanner({ visible, onRetry, icon }) {
  if (!visible) return null;

  return (
    <div className="error-banner" role="alert">
      <div style={{ display: 'flex', alignItems: 'center', gap: 10 }}>
        {icon}
        <span>Sem comunicação com o servidor ou dispositivo. Tentando reconectar automaticamente...</span>
      </div>
      <button type="button" className="ghost-btn" onClick={onRetry}>
        Tentar agora
      </button>
    </div>
  );
}
