/*
  PASTA: src/components/feedback/
  ARQUIVO: Skeleton.jsx
  O QUE FAZ: Exibe blocos placeholders animados enquanto os primeiros dados
  do backend estão carregando, evitando tela vazia ou saltos bruscos.
*/

export function Skeleton({ height = 80, style = {} }) {
  return <div className="skeleton" style={{ height, ...style }} aria-hidden="true" />;
}
