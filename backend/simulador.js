const API_URL = 'http://localhost:3000/api/leituras';
const API_KEY = 'chave-caixa-01';

let passo = 0;

async function enviarLeitura() {
  passo++;
  // Simula: 1-8 conforme (4-6°C), 9-18 porta abre e temp sobe (9-11°C), 19+ fecha e esfria
  let temp_interna = 5.0 + (Math.random() * 0.6 - 0.3);
  let porta_aberta = false;
  let luz_interna = 50;

  if (passo >= 9 && passo <= 18) {
    porta_aberta = true;
    luz_interna = 850;
    temp_interna = 8.5 + (passo - 9) * 0.4;
  } else if (passo > 18 && passo <= 24) {
    porta_aberta = false;
    luz_interna = 60;
    temp_interna = 11.5 - (passo - 18) * 1.1;
  } else if (passo > 24) {
    passo = 0;
  }

  const payload = {
    temp_interna: Number(temp_interna.toFixed(2)),
    temp_externa: Number((28.5 + Math.random() * 0.5).toFixed(2)),
    umidade_externa: Number((54 + Math.random() * 2).toFixed(1)),
    porta_aberta,
    luz_interna,
    alarme_local: temp_interna > 8.0
  };

  try {
    const res = await fetch(API_URL, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json', 'x-api-key': API_KEY },
      body: JSON.stringify(payload)
    });
    const data = await res.json();
    console.log(`[Passo ${passo}] Temp: ${payload.temp_interna}°C | Porta: ${porta_aberta ? 'ABERTA' : 'FECHADA'} => Status: ${data.status}`);
  } catch (err) {
    console.error('Erro ao enviar:', err.message);
  }
}

console.log('📡 Iniciando simulador do ESP32 (enviando a cada 2s)...');
setInterval(enviarLeitura, 2000);
