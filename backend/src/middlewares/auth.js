const jwt = require('jsonwebtoken');
const { Dispositivo } = require('../models');

function autenticarUsuario(req, res, next) {
  const authHeader = req.headers.authorization;
  if (!authHeader) return res.status(401).json({ erro: 'Token não fornecido' });

  const [, token] = authHeader.split(' ');
  if (!token) return res.status(401).json({ erro: 'Formato do header Authorization inválido' });

  try {
    const decoded = jwt.verify(token, process.env.JWT_SECRET);
    req.usuarioId = decoded.id;
    return next();
  } catch {
    return res.status(401).json({ erro: 'Token inválido ou expirado' });
  }
}

async function autenticarDispositivo(req, res, next) {
  try {
    const apiKey = req.headers['x-api-key'];
    if (!apiKey) return res.status(401).json({ erro: 'Header x-api-key obrigatório' });

    const dispositivo = await Dispositivo.findOne({ where: { api_key: apiKey } });
    if (!dispositivo) return res.status(403).json({ erro: 'Dispositivo não autorizado' });

    req.dispositivo = dispositivo;
    return next();
  } catch (err) {
    return res.status(500).json({ erro: 'Erro ao autenticar dispositivo', detalhes: err.message });
  }
}

module.exports = { autenticarUsuario, autenticarDispositivo };
