# Monitor de Cadeia Fria (IoT / ESP32)

Repositorio do projeto de monitoramento de cadeia fria, dividido entre o firmware do dispositivo (firmware/) e a aplicacao de software (backend/ e frontend/) para registro de leituras, controle de faixa de temperatura, histerese, eventos de porta, excursoes e visualizacao no painel.

## 1. Configurar variaveis de ambiente
O arquivo .env nao e versionado por seguranca. Na pasta backend/, copie .env.example para .env e ajuste os valores locais se necessario:

cp backend/.env.example backend/.env

(No PowerShell: Copy-Item backend\.env.example backend\.env)

## 2. Subir o banco de dados
Na pasta backend/, suba o MySQL via Docker:

docker compose up -d

## 3. Rodar o backend e o simulador
Na pasta backend/:

npm install
npm start

Para testar sem o ESP32 em outro terminal (tambem em backend/):

npm run simulador

## 4. Rodar o frontend
Na pasta frontend/:

npm install
npm run dev

## 5. Acesso inicial ao painel
Na primeira inicializacao do backend, o sistema cria um usuario padrao para testes e demonstracao:
- E-mail: admin@cadeiafria.com
- Senha: 123456
