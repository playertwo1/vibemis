# Release: preparar o primeiro AppImage do fork para ROG Xbox Ally

**Estado:** especificação para implementação ou estudo. Este PR não muda o comportamento do aplicativo.

## Bloqueado: Vibemis não abre ou fecha sozinho no SteamOS

Não preparar distribuição pública enquanto a [correção de abertura no SteamOS (#1)](https://github.com/playertwo1/vibemis/pull/1) não estiver validada na Ally, em Desktop e Modo Jogo. O mesmo SHA e checksum testados devem ser os do candidato. A compilação sem publicação pode apoiar o diagnóstico, mas não autoriza tag, release, merge ou instalação remota. Atenção: push de código na branch padrão pode acionar uma alpha; preparar mudanças apenas em branch isolada e usar validação sem publicação quando autorizada. Depois do gate de abertura, executar rollback e a sessão de streaming prevista abaixo.

## Início: evidência e escopo

O fork usa `vibemis-main` e contém o commit `e436e7aab` para a Ally. Não há GitHub Release no fork; os links de download do upstream não entregam este build.

## Meio: roteiro de execução

1. Conferir versão fonte, dependências, receitas AppImage e licenças/notices. Não substituir os links oficiais do upstream enquanto não houver artefato próprio aprovado.
2. Preparar AppImage candidato versionado, SHA-256, notas e comando de build reproduzível. Exigir o rollback da [PR #1](https://github.com/playertwo1/vibemis/pull/1) antes do aceite. Com o mesmo host e perfil, validar controle, toque no menu, pausa/retorno e sessão em Modo Jogo; separar smoke Linux de teste na Ally.
3. Escrever o roteiro de distribuição e o caminho de volta ao build anterior. Usar somente o pacote candidato, sem publicar tag, release ou tocar no dispositivo do dono nesta tarefa.

## Final: critérios de aceite

- [ ] Candidato verificável por checksum, instruções de reprodução e notas do que é específico da Ally.
- [ ] Smoke do binário, teste em Modo Jogo e restauração registrados; se faltar hardware, release bloqueada, sem declarar compatibilidade.
- [ ] Rafael aprova a publicação separadamente.

## Entrega do agente

Registrar SHA, comandos, resultados e o que ficou pendente. Distinguir revisão de código, teste isolado, CI e validação em aparelho. Sem merge, publicação, deploy ou uso de dados reais nesta etapa.
