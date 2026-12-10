# Estudo: medir latência e estabilidade na Ally com referência do Moonlight Qt

**Estado:** especificação para implementação ou estudo. Este PR não muda o comportamento do aplicativo.

## Bloqueado pelo problema de abertura

O dono relatou que o app não abre ou fecha sozinho no SteamOS. [PR #1](https://github.com/playertwo1/vibemis/pull/1) é a prioridade. Pode mapear métricas sem o aparelho; não executar nem publicar comparação de desempenho até o mesmo candidato abrir de forma repetível no Desktop e Modo Jogo. Se não iniciar, registrar **falha de abertura**, não interpretar como FPS zero, latência alta ou bug de streaming.

## Início: evidência e escopo

Referências: [Moonlight Qt](https://github.com/moonlight-stream/moonlight-qt) e [guia de métricas](https://github.com/moonlight-stream/moonlight-docs/wiki/Frequently-Asked-Questions). O Vibemis já deriva dessa base; começar procurando métricas existentes em vez de criar um segundo painel.

## Meio: roteiro de execução

1. Mapear o que a versão do fork e o driver AMD na Ally realmente expõem: FPS recebido/exibido, quadros perdidos, decodificação e atraso de rede. Diferenciar latência de rede de ponta a ponta.
2. Desenhar uma comparação A/B com o mesmo PC host, Wi-Fi, resolução, codec, bitrate e FPS; repetir sessões curtas, registrando dados em Modo Jogo. Se não houver Ally disponível, entregar roteiro e dados marcados como simulados/ausentes.
3. Recomendar quais métricas ficam na UI e quais no diagnóstico. Não copiar interface, instalar pacote no dispositivo ou prometer ganho de FPS sem evidência.

## Final: critérios de aceite

- [ ] Roteiro A/B repetível com tabela por build e condições iguais.
- [ ] Mostra quadros perdidos e as métricas de atraso realmente disponíveis; valores ausentes são marcados.
- [ ] Recomendação prática: o que manter, medir de novo ou descartar, com links.

## Entrega do agente

Registrar SHA, comandos, resultados e o que ficou pendente. Distinguir revisão de código, teste isolado, CI e validação em aparelho. Sem merge, publicação, deploy ou uso de dados reais nesta etapa.
