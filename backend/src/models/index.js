const { DataTypes } = require('sequelize');
const sequelize = require('../config/database');

const Usuario = sequelize.define('Usuario', {
  nome: { type: DataTypes.STRING, allowNull: false },
  email: { type: DataTypes.STRING, allowNull: false, unique: true },
  senha_hash: { type: DataTypes.STRING, allowNull: false }
}, { tableName: 'usuarios' });

const Dispositivo = sequelize.define('Dispositivo', {
  nome: { type: DataTypes.STRING, allowNull: false },
  api_key: { type: DataTypes.STRING, allowNull: false, unique: true },
  temp_min: { type: DataTypes.FLOAT, defaultValue: 2.0 },
  temp_max: { type: DataTypes.FLOAT, defaultValue: 8.0 },
  histerese: { type: DataTypes.FLOAT, defaultValue: 0.5 },
  tempo_min_excursao_seg: { type: DataTypes.INTEGER, defaultValue: 15 },
  tempo_max_porta_seg: { type: DataTypes.INTEGER, defaultValue: 15 }
}, { tableName: 'dispositivos' });

const Leitura = sequelize.define('Leitura', {
  temp_interna: { type: DataTypes.FLOAT, allowNull: false },
  temp_externa: { type: DataTypes.FLOAT, allowNull: true },
  umidade_interna: { type: DataTypes.FLOAT, allowNull: true },
  umidade_externa: { type: DataTypes.FLOAT, allowNull: true },
  porta_aberta: { type: DataTypes.BOOLEAN, defaultValue: false },
  luz_interna: { type: DataTypes.FLOAT, allowNull: true },
  alarme_local: { type: DataTypes.BOOLEAN, defaultValue: false },
  status_calculado: { type: DataTypes.STRING, defaultValue: 'CONFORME' },
  lido_em: { type: DataTypes.DATE, defaultValue: DataTypes.NOW }
}, { tableName: 'leituras' });

const EventoPorta = sequelize.define('EventoPorta', {
  aberta_em: { type: DataTypes.DATE, allowNull: false },
  fechada_em: { type: DataTypes.DATE, allowNull: true },
  duracao_seg: { type: DataTypes.INTEGER, allowNull: true },
  luz_detectada: { type: DataTypes.BOOLEAN, defaultValue: false }
}, { tableName: 'eventos_porta' });

const Excursao = sequelize.define('Excursao', {
  tipo: { type: DataTypes.STRING, allowNull: false }, // TEMPERATURA_ALTA, TEMPERATURA_BAIXA, PORTA_ABERTA, LUMINOSIDADE_ALTA
  inicio: { type: DataTypes.DATE, allowNull: false },
  fim: { type: DataTypes.DATE, allowNull: true },
  temp_max: { type: DataTypes.FLOAT, allowNull: true },
  temp_min: { type: DataTypes.FLOAT, allowNull: true },
  duracao_seg: { type: DataTypes.INTEGER, allowNull: true },
  ativa: { type: DataTypes.BOOLEAN, defaultValue: true }
}, { tableName: 'excursoes' });

// Relacionamentos
Dispositivo.hasMany(Leitura, { foreignKey: 'dispositivo_id' });
Leitura.belongsTo(Dispositivo, { foreignKey: 'dispositivo_id' });

Dispositivo.hasMany(EventoPorta, { foreignKey: 'dispositivo_id' });
EventoPorta.belongsTo(Dispositivo, { foreignKey: 'dispositivo_id' });

Dispositivo.hasMany(Excursao, { foreignKey: 'dispositivo_id' });
Excursao.belongsTo(Dispositivo, { foreignKey: 'dispositivo_id' });

module.exports = { sequelize, Usuario, Dispositivo, Leitura, EventoPorta, Excursao };