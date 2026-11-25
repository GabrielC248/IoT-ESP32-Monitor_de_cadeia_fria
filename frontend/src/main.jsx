/*
  ARQUIVO: src/main.jsx
  O QUE FAZ: Ponto de entrada do React. Carrega os tokens e estilos globais
  e monta o componente App na página.
*/

import React from 'react';
import ReactDOM from 'react-dom/client';
import './styles/tokens.css';
import './styles/global.css';
import App from './App.jsx';

ReactDOM.createRoot(document.getElementById('root')).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>
);
