# Semana 1 — Análise do PCSA00068 (2026-12-13)

Fontes: `logs/*.log`, `logs/stage_times.tsv`, `<library>/decrypted/PCSA00068/analysis/*.data.json`, as tabelas HLE de `tools/nativ/runtime/**/*.c` e `tools/nativ/decrypt/nidmap.tsv`.

## Tempos por estágio
| Estágio | Tempo | Exit |
|---|---|---|
| firmware | 13 s | 0 |
| add (`--no-build`) | 28 s | 0 |
| import | 1 s | 0 |
| analyze | 140 s | 0 |

Os blocos `NativeCommandError` nos logs são cosméticos. O PowerShell 5.1 marca como erro tudo o que o Python escreve em stderr, mesmo avisos (`note:`, `guest fix`). Todos os estágios terminaram com exit 0.

## Firmware
- PUP versão 3.74, build 571880.
- os0: 55 SELFs decifrados e 12 que falharam. Os 12 são módulos seguros em `sm/`, que o Nativ diz não serem necessários.
- vs0: 246 SELFs decifrados, 0 falhas.

## Jogo
- Versão 1.00, título `Sly Cooper: Thieves in Time™`. O `add` decifrou 5 SELFs, sem falhas.
- O `sce_sys/about/right.suprx` não bateu com o próprio digest SHA-256. O Nativ o ignorou porque fica fora do código do jogo.
- Pack experimental gerado com `MODULES = "libc libgxm_es4 libgpu_es4 libfios2"`. O SHA-256 do `eboot` para a v1.00 é `bfe73ae5cbe442a65cbb79832526f8d0a1dd6d757bd3bbd1939cd4106035c3b7`.
- Módulo principal: `Sly4_Psp2_Disc_Ship`, com 35.967 funções, 37.652 faixas de código e `.text` de 8.546.108 bytes.
- O `import` informa 30 bibliotecas, 426 funções importadas (411 com nome) e 5 variáveis.

## Módulos do firmware recompilados
| Módulo | Funções | Imports |
|---|---|---|
| SceLibc | 1.216 | 42 |
| SceGxm | 470 | 73 |
| SceGpuEs4User | 65 | 17 |
| SceLibFios2 | 514 | 80 |

## Cobertura estática dos imports do eboot
Cada import foi classificado assim:
- **hle**: o runtime do Nativ implementa o nome numa tabela `HleEntry`.
- **module**: um dos módulos recompilados exporta o nome ou o NID.
- **none**: nenhum dos dois. Segundo `runtime/core/main.c`, uma chamada sem implementação nem export **retorna 0**.

**Total: 427 entradas. hle 270, module 132, none 25. Cobertura estática: 402/427 = 94,1%.**
O total é 427 e não os 426 do log do `import`, porque a análise tem um símbolo nomeado a mais.

| Biblioteca | hle | module | none |
|---|---|---|---|
| SceGxm | 0 | 101 | 0 |
| SceLibc | 36 | 18 | 0 |
| SceNgs | 35 | 0 | 0 |
| SceLibKernel | 29 | 1 | 0 |
| SceFios2 | 23 | 4 | 0 |
| SceNet | 24 | 0 | 0 |
| SceCommonDialog | 22 | 0 | 1 |
| SceThreadmgr | 17 | 0 | 0 |
| ? | 1 | 2 | 13 |
| SceLibm | 10 | 5 | 0 |
| SceAppUtil | 9 | 0 | 0 |
| SceCamera | 7 | 0 | 1 |
| SceNpTrophy | 8 | 0 | 0 |
| SceNpTus | 0 | 0 | 8 |
| SceNetCtl | 7 | 0 | 0 |
| SceNpManager | 6 | 0 | 0 |
| SceMotion | 5 | 0 | 0 |
| SceAudio | 5 | 0 | 0 |
| SceIofilemgr | 5 | 0 | 0 |
| SceSysmem | 4 | 0 | 0 |
| SceDisplay | 3 | 0 | 0 |
| SceSysmodule | 1 | 0 | 2 |
| SceTouch | 3 | 0 | 0 |
| SceCtrl | 2 | 0 | 0 |
| SceRtcUser | 2 | 0 | 0 |
| SceHttp | 2 | 0 | 0 |
| SceSsl | 2 | 0 | 0 |
| SceDisplayUser | 1 | 0 | 0 |
| SceAppMgrUser | 1 | 0 | 0 |
| SceLibstdcxx | 0 | 1 | 0 |

### Imports sem implementação (25)
- `libsmart_0C6A1DA8` (desconhecida no nidmap)
- `libsmart_23EDFA9A` (desconhecida no nidmap)
- `libsmart_43DF6D9C` (desconhecida no nidmap)
- `libsmart_52EB57E4` (desconhecida no nidmap)
- `libsmart_55C37F31` (desconhecida no nidmap)
- `libsmart_58979C84` (desconhecida no nidmap)
- `libsmart_5A31446E` (desconhecida no nidmap)
- `libsmart_5A9EC64D` (desconhecida no nidmap)
- `libsmart_6807CA97` (desconhecida no nidmap)
- `libsmart_A3A82B99` (desconhecida no nidmap)
- `libsmart_C1AD43BC` (desconhecida no nidmap)
- `libsmart_CB30BD4D` (desconhecida no nidmap)
- `libsmart_F10FDDD1` (desconhecida no nidmap)
- `sceCameraSetISO` (SceCamera)
- `sceCommonDialogSetConfigParam` (SceCommonDialog)
- `sceNpTusCreateRequest` (SceNpTus)
- `sceNpTusCreateTitleCtx` (SceNpTus)
- `sceNpTusDeleteRequest` (SceNpTus)
- `sceNpTusDeleteTitleCtx` (SceNpTus)
- `sceNpTusGetData` (SceNpTus)
- `sceNpTusInit` (SceNpTus)
- `sceNpTusSetData` (SceNpTus)
- `sceNpTusTerm` (SceNpTus)
- `sceSysmoduleLoadModule` (SceSysmodule)
- `sceSysmoduleUnloadModule` (SceSysmodule)

## Leitura dos resultados
- **libsmart (13 imports):** corrigido em 2026-12-13 04:22: a biblioteca tem chamadas no código do jogo (logs/21_gaps_static.md) e o próprio libsmart.suprx contém os 13 NIDs (logs/21_libsmart_static.md). Não é só recurso opcional de câmera. Incluí-lo em MODULES ainda não foi testado.
- **SceNpTus (8):** armazenamento online da PSN. Retornar 0 não deve travar o jogo offline; a Semana 3 confirma.
- **`sceSysmoduleLoadModule` e `sceSysmoduleUnloadModule`:** retornam 0, o que significa sucesso. Essa é a função com mais risco de esconder uma falha.
- **Limite do método:** "hle" quer dizer só que o nome existe numa tabela. A implementação pode ser parcial. A cobertura real sai do `vitarecomp gaps PCSA00068`, depois do `run` ou do `test`, na Semana 3.
- **Shaders:** o `analyze` não conta shaders. Eles são registrados durante a execução (`vitarecomp recipes`), então ficam para a Semana 3.
