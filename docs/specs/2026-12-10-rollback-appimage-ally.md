# Correção: preservar a instalação anterior do Vibemis na Ally

**Estado:** especificação para implementação ou estudo. Este PR não muda o comportamento do aplicativo.

## Início: evidência e escopo

O [deploy da Ally](https://github.com/playertwo1/vibemis/blob/e436e7aab/scripts/deploy-ally-appimage.sh) instala o candidato sobre o executável em uso. A etapa de backup cobre um arquivo legado em Downloads, não a instalação ativa. O smoke de `--help`/`--version` não prova Modo Jogo.

## Meio: roteiro de execução

1. Mapear instalação, link/atalho `.desktop` e updater existente; verificar se já há lógica de troca e rollback reutilizável no fork.
2. Após validar o candidato, preservar a versão ativa em cópia distinta e verificar integridade antes de qualquer substituição. Fazer troca atômica; preparar rollback documentado que mantém caminho e atalho estáveis. Falha no backup interrompe o deploy antes de tocar no executável ativo.
3. Testar o script em HOME temporária com artefatos fictícios: primeira instalação, atualização, falha de cópia, candidata rejeitada e restauração. Não remover automaticamente instaladores ou dados reais.

## Final: critérios de aceite

- [ ] A versão ativa anterior é recuperável byte a byte, inclusive após falha da nova versão.
- [ ] Atalho continua apontando para o mesmo destino e erros não quebram a versão anterior.
- [ ] Teste de rollback no Modo Jogo da Ally é gate de release; se indisponível, declarar pendência. Não instalar na Ally sem autorização.

## Entrega do agente

Registrar SHA, comandos, resultados e o que ficou pendente. Distinguir revisão de código, teste isolado, CI e validação em aparelho. Sem merge, publicação, deploy ou uso de dados reais nesta etapa.
