/*
  PASTA: src/pages/
  ARQUIVO: Login.jsx
  O QUE FAZ: Tela de acesso do responsável técnico, usando o AuthContext
  para autenticar com e-mail e senha e salvar o token JWT.
*/

import { useState } from 'react';
import { useAuth } from '../context/AuthContext';
import { Icon } from '../components/Icons';

export function Login() {
  const { login } = useAuth();
  const [email, setEmail] = useState('admin@cadeiafria.com');
  const [senha, setSenha] = useState('123456');
  const [erro, setErro] = useState('');
  const [enviando, setEnviando] = useState(false);

  async function handleSubmit(e) {
    e.preventDefault();
    setErro('');
    setEnviando(true);
    try {
      await login(email, senha);
    } catch (err) {
      setErro(err.response?.data?.erro || 'Não foi possível conectar ao servidor.');
    } finally {
      setEnviando(false);
    }
  }

  return (
    <div className="login-page">
      <div className="login-card">
        <div style={{ display: 'flex', alignItems: 'center', gap: 10, marginBottom: 6 }}>
          <div className="brand-icon">
            <Icon.Thermometer size={17} />
          </div>
          <h1 style={{ fontSize: 18, margin: 0, fontWeight: 600 }}>Monitor de Cadeia Fria</h1>
        </div>
        <p style={{ margin: '0 0 22px', fontSize: 13, color: 'var(--text-muted)' }}>
          Instrumentação e controle térmico · faixa 2 a 8 °C
        </p>

        {erro && (
          <div className="error-banner" style={{ marginBottom: 16, padding: '10px 12px' }}>
            <span>{erro}</span>
          </div>
        )}

        <form onSubmit={handleSubmit} style={{ display: 'flex', flexDirection: 'column', gap: 14 }}>
          <div>
            <label className="field-label" htmlFor="email">E-mail do responsável</label>
            <input
              id="email"
              type="email"
              className="field-input"
              value={email}
              onChange={(e) => setEmail(e.target.value)}
              required
            />
          </div>
          <div>
            <label className="field-label" htmlFor="senha">Senha</label>
            <input
              id="senha"
              type="password"
              className="field-input"
              value={senha}
              onChange={(e) => setSenha(e.target.value)}
              required
            />
          </div>
          <button type="submit" className="primary-btn" style={{ marginTop: 6 }} disabled={enviando}>
            {enviando ? 'Entrando...' : 'Entrar no painel'}
          </button>
        </form>
      </div>
    </div>
  );
}
