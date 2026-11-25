/*
  PASTA: src/components/
  ARQUIVO: Topbar.jsx
  O QUE FAZ: Barra superior limpa com o título do sistema, abas de navegação,
  nome do responsável, botão de tema e botão Sair.
*/

import { Icon } from './Icons';

export function Topbar({ aba, setAba, usuario, tema, alternarTema, onLogout }) {
  return (
    <header className="topbar">
      <div className="topbar-inner">
        <div className="brand">
          <div className="brand-icon">
            <Icon.Thermometer size={17} />
          </div>
          <span>Monitor de Cadeia Fria</span>
        </div>

        <nav className="nav-tabs" aria-label="Navegação principal">
          <button
            type="button"
            className={`nav-btn ${aba === 'dashboard' ? 'active' : ''}`}
            onClick={() => setAba('dashboard')}
          >
            Monitoramento
          </button>
          <button
            type="button"
            className={`nav-btn ${aba === 'relatorios' ? 'active' : ''}`}
            onClick={() => setAba('relatorios')}
          >
            Relatórios
          </button>
          <button
            type="button"
            className={`nav-btn ${aba === 'config' ? 'active' : ''}`}
            onClick={() => setAba('config')}
          >
            Configurações
          </button>
        </nav>

        <div className="topbar-actions">
          <span className="user-pill">{usuario?.nome}</span>
          <button
            type="button"
            className="icon-btn"
            onClick={alternarTema}
            title={tema === 'light' ? 'Ativar tema escuro' : 'Ativar tema claro'}
            aria-label="Alternar tema"
          >
            {tema === 'light' ? <Icon.Moon size={16} /> : <Icon.Sun size={16} />}
          </button>
          <button type="button" className="ghost-btn" onClick={onLogout}>
            <Icon.LogOut size={14} />
            Sair
          </button>
        </div>
      </div>
    </header>
  );
}
