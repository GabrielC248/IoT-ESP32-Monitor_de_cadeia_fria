/*
  ARQUIVO: src/App.jsx
  O QUE FAZ: Orquestra a sessão (AuthProvider), o tema, a barra superior,
  o banner de conexão e a alternância entre as páginas (Dashboard, Relatórios e Configurações).
*/

import { useState } from 'react';
import { AuthProvider, useAuth } from './context/AuthContext';
import { useTheme } from './hooks/useTheme';
import { useMonitorData } from './hooks/useMonitorData';
import { Topbar } from './components/Topbar';
import { ConnectionBanner } from './components/feedback/ConnectionBanner';
import { Icon } from './components/Icons';
import { Login } from './pages/Login';
import { Dashboard } from './pages/Dashboard';
import { Relatorios } from './pages/Relatorios';
import { Configuracoes } from './pages/Configuracoes';

function MonitorShell() {
  const { isAuthenticated, usuario, logout } = useAuth();
  const { tema, alternarTema } = useTheme();
  const [aba, setAba] = useState('dashboard');

  const {
    dispositivo,
    ultimaLeitura,
    statusAtual,
    luzThreshold,
    leituras,
    eventosPorta,
    excursoes,
    config,
    setConfig,
    carregando,
    erroConexao,
    segundosDesdeUltima,
    carregarDados
  } = useMonitorData({
    isAuthenticated,
    pausarSyncConfig: aba === 'config',
    onUnauthorized: logout
  });

  if (!isAuthenticated) {
    return <Login />;
  }

  return (
    <div className="app-shell">
      <Topbar
        aba={aba}
        setAba={setAba}
        usuario={usuario}
        tema={tema}
        alternarTema={alternarTema}
        onLogout={logout}
      />

      <main className="main-container">
        <ConnectionBanner
          visible={erroConexao}
          onRetry={carregarDados}
          icon={<Icon.WifiOff size={18} />}
        />

        {aba === 'dashboard' && (
          <Dashboard
            dispositivo={dispositivo}
            ultimaLeitura={ultimaLeitura}
            statusAtual={statusAtual}
            luzThreshold={luzThreshold}
            leituras={leituras}
            eventosPorta={eventosPorta}
            config={config}
            carregando={carregando}
            segundosDesdeUltima={segundosDesdeUltima}
          />
        )}

        {aba === 'relatorios' && <Relatorios excursoes={excursoes} />}

        {aba === 'config' && (
          <Configuracoes
            dispositivoId={dispositivo?.id}
            config={config}
            setConfig={setConfig}
            onSaved={carregarDados}
          />
        )}
      </main>
    </div>
  );
}

export default function App() {
  return (
    <AuthProvider>
      <MonitorShell />
    </AuthProvider>
  );
}
