# Correção: Vibemis não abre ou fecha sozinho no SteamOS

**Estado:** especificação para implementação ou estudo. Este PR não muda o comportamento do aplicativo.

## Bloqueador reportado em 10/12: o aplicativo não abre ou fecha sozinho

**Evidência do dono:** na ROG Xbox Ally com SteamOS, a falha ocorre antes de conectar ao PC. Ainda não foi confirmado se acontece em Desktop, Modo Jogo ou nos dois, nem qual AppImage e versão do SteamOS foram usados. O rollback continua como proteção, não como diagnóstico da abertura.

### Início: isolar o ponto em que fecha
1. Registrar somente versão do SteamOS, modo, versão/origem e SHA-256 do AppImage, ponto de abertura e primeiro erro relevante com dados pessoais removidos. O fork não tem release publicada; distinguir AppImage local, build do upstream e atalho apontando para outro arquivo.
2. Comparar o mesmo AppImage no Desktop e no Modo Jogo. Fazer uma abertura normal de interface sem host conectado e observar se chega à tela inicial e permanece aberta. Comparar com uma build upstream conhecida, somente como controle, no mesmo aparelho e condições. Não reinstalar nem apagar perfil ou emparelhamento para diagnosticar.

### Meio: corrigir apenas a camada demonstrada
3. Se a abertura normal falhar e a de extração funcionar, olhar a camada AppImage/FUSE antes de Qt. Usar `--appimage-extract-and-run` só como diagnóstico reversível, conforme [AppImage](https://docs.appimage.org/user-guide/troubleshooting/fuse.html). Não instalar FUSE, trocar bibliotecas do SteamOS nem desativar proteções como tentativa cega.
4. Se ambas falharem, usar erro/exit code e log de início para checar bibliotecas empacotadas, Qt/QPA, carregamento VA-API/Vulkan ou inicialização da interface. Se apenas o Modo Jogo falhar, primeiro confirmar o executável chamado pelo atalho e separar ambiente Gamescope/overlay de um defeito no pacote. Não alterar codec, VRR, input e instalador todos juntos.
5. Fechar lacunas de verificação: o [script de deploy](https://github.com/playertwo1/vibemis/blob/e436e7aab/scripts/deploy-ally-appimage.sh#L132-L137) aceita `--help` ou `--version`, sem abrir a UI. O [job de overlay](https://github.com/playertwo1/vibemis/blob/e436e7aab/.github/workflows/dev-build.yml#L264-L300) lista só os dois testes antigos; conferir também `tst_quickmenuhittest` e `tst_allyprofile` na matriz. Esses testes não substituem a abertura real. Se o CI for usado, manter a validação sem mintar tags/releases; não acionar workflows que possam publicar sem autorização.

### Final: gate de funcionamento
- [ ] Reproduzir o relato ou capturar o primeiro erro; associar a mudança mínima à evidência, sem afirmar causa não demonstrada.
- [ ] Mesmo AppImage abre a interface em Modo Desktop e pelo atalho em Modo Jogo, sem precisar de host e sem fechar sozinho; três aberturas a frio em cada modo e ao menos 60 s em tela numa sessão.
- [ ] Validar controle básico, saída normal e rollback sem perda de configuração. Registrar SHA, dispositivo e condições. Sem Ally, registrar como **pendente**, não declarar resolvido.
- [ ] [Release #2](https://github.com/playertwo1/vibemis/pull/2) e [benchmark #3](https://github.com/playertwo1/vibemis/pull/3) aguardam esse gate.

## Backup e rollback: evidência e escopo

O [deploy da Ally](https://github.com/playertwo1/vibemis/blob/e436e7aab/scripts/deploy-ally-appimage.sh) instala o candidato sobre o executável em uso. A etapa de backup cobre um arquivo legado em Downloads, não a instalação ativa. O smoke de `--help`/`--version` não prova Modo Jogo.

## Backup e rollback: roteiro

1. Mapear instalação, link/atalho `.desktop` e updater existente; verificar se já há lógica de troca e rollback reutilizável no fork.
2. Após validar o candidato, preservar a versão ativa em cópia distinta e verificar integridade antes de qualquer substituição. Fazer troca atômica; preparar rollback documentado que mantém caminho e atalho estáveis. Falha no backup interrompe o deploy antes de tocar no executável ativo.
3. Testar o script em HOME temporária com artefatos fictícios: primeira instalação, atualização, falha de cópia, candidata rejeitada e restauração. Não remover automaticamente instaladores ou dados reais.

## Backup e rollback: aceite complementar

- [ ] A versão ativa anterior é recuperável byte a byte, inclusive após falha da nova versão.
- [ ] Atalho continua apontando para o mesmo destino e erros não quebram a versão anterior.
- [ ] Teste de rollback no Modo Jogo da Ally é gate de release; se indisponível, declarar pendência. Não instalar na Ally sem autorização.

## Entrega do agente

Registrar SHA, comandos, resultados e o que ficou pendente. Distinguir revisão de código, teste isolado, CI e validação em aparelho. Sem merge, publicação, deploy ou uso de dados reais nesta etapa.

## Implementado neste PR

**A falha de abertura na Ally continua NOT RUN / pendente.** Nada aqui diagnostica nem corrige o relato "não abre ou fecha sozinho"; o PR entrega só a proteção de rollback e cobertura de testes.

- `scripts/deploy-ally-appimage.sh`: antes de substituir, copia a instalação ativa para `~/backups/vibemis/<sha256>.AppImage` e confere o SHA-256. A candidata é copiada para um temporário no mesmo diretório, conferida e trocada com `mv`. Falha na cópia ou no backup não toca no executável ativo. Cópias antigas não são apagadas automaticamente. O caminho `~/Applications/Vibemis.AppImage` e o `.desktop` não mudam.
- Rollback: feche o Vibemis e rode `./scripts/deploy-ally-appimage.sh --rollback`. Restaura byte a byte a versão substituída pelo último deploy; recusa backup corrompido.
- O AppImage legado em Downloads só é removido se a cópia em `~/backups/steamos-pre-opt/` for idêntica.
- `scripts/test-deploy-ally-appimage.sh`: HOME temporária e AppImages fictícios; cobre primeira instalação, atualização, falha de cópia, falha de backup, candidata rejeitada, restauração e backup corrompido. Não roda no CI.
- `.github/workflows/dev-build.yml`: o job `Tests` passa a rodar `tst_quickmenuhittest` e `tst_allyprofile`.

O rollback cobre o que o script de deploy substitui. A atualização feita pelo próprio app continua usando `Vibemis.AppImage.old`.

## Pendente na Ally

- [ ] Reproduzir a falha de abertura (Desktop e Modo Jogo) e capturar o primeiro erro, com SHA-256 e versão do AppImage.
- [ ] Três aberturas a frio em cada modo, sessão de 60 s ou mais e saída normal.
- [ ] Deploy e `--rollback` no aparelho, com o atalho do Modo Jogo.
- [ ] Releases e benchmark (PRs #2 e #3) seguem bloqueados por este gate.

Não foi adicionado log de diagnóstico de inicialização.
