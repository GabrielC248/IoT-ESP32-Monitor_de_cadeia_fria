/*
  PASTA: src/hooks/
  ARQUIVO: useTheme.js
  O QUE FAZ: Controla o tema claro/escuro da interface. Lê a preferência
  do sistema operacional na primeira vez, aplica o atributo no HTML e salva a escolha.
*/

import { useState, useEffect, useCallback } from 'react';

export function useTheme() {
  const [tema, setTema] = useState(() => {
    const salvo = localStorage.getItem('tema');
    if (salvo) return salvo;
    return window.matchMedia?.('(prefers-color-scheme: dark)').matches ? 'dark' : 'light';
  });

  useEffect(() => {
    document.documentElement.setAttribute('data-theme', tema);
    localStorage.setItem('tema', tema);
  }, [tema]);

  const alternarTema = useCallback(() => {
    setTema((prev) => (prev === 'light' ? 'dark' : 'light'));
  }, []);

  return { tema, setTema, alternarTema };
}
