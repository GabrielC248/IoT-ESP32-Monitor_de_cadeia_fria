/*
  PASTA: src/hooks/
  ARQUIVO: useMonitorData.js
  O QUE FAZ: É o motor de dados do painel. Busca status, leituras, eventos de porta
  e excursões no backend a cada 2 segundos, além de controlar carregamento,
  erro de conexão e o contador de segundos da última leitura.
*/

import { useState, useEffect, useCallback } from 'react';
import api from '../services/api';
import { formatarHora } from '../utils/format';

export function useMonitorData({ isAuthenticated, pausarSyncConfig = false, onUnauthorized }) {
  const [statusData, setStatusData] = useState(null);
  const [leituras, setLeituras] = useState([]);
  const [eventosPorta, setEventosPorta] = useState([]);
  const [excursoes, setExcursoes] = useState([]);
  const [config, setConfig] = useState({
    temp_min: 2,
    temp_max: 8,
    histerese: 0.5,
    tempo_min_excursao_seg: 15,
    tempo_max_porta_seg: 15
  });

  const [carregando, setCarregando] = useState(true);
  const [erroConexao, setErroConexao] = useState(false);
  const [agoraTick, setAgoraTick] = useState(Date.now());

  useEffect(() => {
    const t = setInterval(() => setAgoraTick(Date.now()), 1000);
    return () => clearInterval(t);
  }, []);

  const carregarDados = useCallback(async () => {
    if (!isAuthenticated) return;
    try {
      const [resStatus, resLeituras, resPorta, resExcursoes] = await Promise.all([
        api.get('/status'),
        api.get('/leituras?limite=40'),
        api.get('/eventos-porta'),
        api.get('/excursoes')
      ]);

      setStatusData(resStatus.data);
      setLeituras(
        resLeituras.data.map((l) => ({
          ...l,
          hora: formatarHora(l.lido_em)
        }))
      );
      setEventosPorta(resPorta.data);
      setExcursoes(resExcursoes.data);
      setErroConexao(false);
      setCarregando(false);

      if (resStatus.data?.dispositivo && !pausarSyncConfig) {
        const d = resStatus.data.dispositivo;
        setConfig({
          temp_min: d.temp_min,
          temp_max: d.temp_max,
          histerese: d.histerese,
          tempo_min_excursao_seg: d.tempo_min_excursao_seg,
          tempo_max_porta_seg: d.tempo_max_porta_seg
        });
      }
    } catch (err) {
      setCarregando(false);
      if (err.response?.status === 401) {
        onUnauthorized?.();
      } else {
        setErroConexao(true);
      }
    }
  }, [isAuthenticated, pausarSyncConfig, onUnauthorized]);

  useEffect(() => {
    if (!isAuthenticated) {
      setCarregando(true);
      return;
    }
    carregarDados();
    const timer = setInterval(carregarDados, 2000);
    return () => clearInterval(timer);
  }, [isAuthenticated, carregarDados]);

  const ultimaLeitura = statusData?.ultimaLeitura || null;
  const segundosDesdeUltima = ultimaLeitura
    ? Math.max(0, Math.floor((agoraTick - new Date(ultimaLeitura.lido_em).getTime()) / 1000))
    : null;

  return {
    statusData,
    dispositivo: statusData?.dispositivo || null,
    ultimaLeitura,
    statusAtual: statusData?.status || 'CONFORME',
    luzThreshold: statusData?.luzThreshold ?? 800,
    leituras,
    eventosPorta,
    excursoes,
    config,
    setConfig,
    carregando,
    erroConexao,
    segundosDesdeUltima,
    carregarDados
  };
}
