const express = require('express');
const cors = require('cors');
const bcrypt = require('bcryptjs');
require('dotenv').config();

const { sequelize, Usuario, Dispositivo } = require('./models');
const authRoutes = require('./routes/auth');
const apiRoutes = require('./routes/api');

const app = express();
app.use(cors());
app.use(express.json());

app.get('/', (req, res) => res.json({ status: 'API Monitor de Cadeia Fria online!' }));
app.use('/api/auth', authRoutes);
app.use('/api', apiRoutes);

async function iniciar() {
  try {
    if (!process.env.JWT_SECRET) {
      throw new Error('Variável de ambiente JWT_SECRET não definida no .env');
    }

    await sequelize.authenticate();
    // Usa sync() sem alter:true para evitar duplicação de índices UNIQUE no MySQL a cada reinicialização
    await sequelize.sync();
    console.log('✅ Conectado ao MySQL e tabelas sincronizadas!');

    // Cria usuário padrão para facilitar os testes e a demo
    const adminExiste = await Usuario.findOne({ where: { email: 'admin@cadeiafria.com' } });
    if (!adminExiste) {
      const senha_hash = await bcrypt.hash('123456', 10);
      await Usuario.create({ nome: 'Responsável Técnico', email: 'admin@cadeiafria.com', senha_hash });
      console.log('👤 Usuário padrão criado: admin@cadeiafria.com / 123456');
    }

    // Cria dispositivo padrão para o ESP32
    const dispExiste = await Dispositivo.findOne({ where: { api_key: 'chave-caixa-01' } });
    if (!dispExiste) {
      await Dispositivo.create({ nome: 'Caixa Térmica 01 (Vacinas)', api_key: 'chave-caixa-01' });
      console.log('📦 Dispositivo padrão criado (x-api-key: chave-caixa-01)');
    }

    const PORT = process.env.PORT || 3000;
    app.listen(PORT, '0.0.0.0', () => {
      console.log(`🚀 Servidor rodando em http://localhost:${PORT}`);
    });
  } catch (err) {
    console.error('❌ Erro ao iniciar servidor:', err.message);
    process.exit(1);
  }
}

iniciar();
