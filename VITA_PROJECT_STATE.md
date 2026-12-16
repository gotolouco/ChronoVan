# sly4_vita_pc — Estado do Projeto

**Alvo:** Sly Cooper: Thieves in Time (PS Vita, PCSA00068 US). O objetivo é uma build nativa para PC por recompilação estática com o Project Nativ (`TheLostPantheon/nativ`).
**Ferramenta:** só o Nativ. Nenhum pipeline paralelo está no escopo.
**Raiz:** `<raiz do repositório>` (a pasta deste projeto). Fica isolada de `sly2_pc`.

## Resultado central
Este projeto não mede horas jogadas. Mede até onde o Sly 4 chega no pipeline do Nativ e mede o custo de cada bloqueio. Os resultados principais são:
- o tempo de cada estágio (`firmware`, `add`, `analyze`, `recompile`, `build`, `run`);
- a contagem e a taxa de NIDs resolvidos, sem implementação (stub) e ausentes, por módulo;
- os shaders: total, quantos traduzem e quantos falham;
- as funções recompiladas e as que falham;
- o ponto de bloqueio: o estágio e o sintoma, com o log em `logs/`.

## Fase 0 — Descoberta (2026-12-13) ✔
- Pastas `docs/`, `tools/`, `overrides/`, `logs/` e `extracted/` criadas, além do `.gitignore`. O `.gitignore` bloqueia `pkg/`, `extracted/`, `out/`, `build/`, `dump/` e os arquivos `*.pkg *.bin *.vpk *.pup *.self *.suprx *.elf *.iso *.chd`.
- O PKG tem 3.507.559.088 bytes e nome aleatório. Cabeçalho e SHA-256 conferidos; ver Pré-Fase 1.
- Licença: arquivo `pkg/rnVbfH43xwQ0AZ4UURQAA`, de 512 bytes (é um RIF). Content ID `UP9000-PCSA00068_00-0000000000000000`. SHA-256 `4989d0e8556b49cf7a0e85ff143f87f22a46773228c72488c5a34387f65b40c5`. Não existe arquivo chamado `work.bin`.
- Toolchain encontrado em disco (presença no PATH não verificada):
  - git: `C:\Program Files\Git\cmd\git.exe`;
  - Python 3.12, 3.10 e 3.8;
  - CMake 3.31 e Ninja, que vêm com o VS 2022 Build Tools;
  - MSVC `cl.exe` 14.44.35207.
- **Faltam:** clang/clang-cl, llvm-readelf, pkg2zip, Vita3K e `PSVUPDAT.PUP`.
- O Nativ não tem pack próprio para PCSA00068. Mesmo assim, o `import` gera um pack **experimental** a partir da cópia, em `<library>/packs/PCSA00068/pack.toml`, sem hooks e sem suporte (`pipeline/vitarecomp.py`, linhas 29–30 e 556–560). A Fase 3 parte desse pack gerado. Os packs listados no README são para PCSA00107, PCSA00029, PCSA00014 e PCSE00640, e cada um casa o jogo pelo SHA-256 do programa principal.

## Pré-Fase 1 — Prontidão (2026-12-13)
- **Raiz decidida:** `sly4_pc`. Não haverá pasta `sly4_vita_pc`.
- **Firmware:** `firmware/PSVUPDAT.PUP`, com 133.834.240 bytes. SHA-256 `6ef6dc8da6db026f28647713e473486d770087a605c52a8d751bfca7478386cf`.
- **Nativ:** clonado em `tools/nativ`, com o `.venv` criado. O `requirements.txt` pede `capstone==5.0.9` e `pycryptodome==3.24.0`.
- **Licença: OK sem renomear.** Em `pipeline/licenses.py`, a função `looks_like_licence` aceita um arquivo sem extensão desde que tenha o tamanho de um RIF e um title ID válido. O account ID é igual a `0x0123456789ABCDEF`, ou seja, é do tipo NoNpDrm, o único que o Nativ guarda. O title ID é `PCSA00068`. O Nativ copia a licença para `<dump>/licenses/<content id>.rif`.
- **PKG verificado** (`logs/toolchain_probe.txt`, 2026-12-13 02:52):
  - magic `7F-50-4B-47`, ou seja `\x7FPKG`;
  - content ID `UP9000-PCSA00068_00-0000000000000000`, o mesmo da licença;
  - SHA-256 `36DA219C3A7220EFC1BD40C19A488DE9FCA7DD4F7FA30DC414604547031BAC85`.
- **`.venv` do Nativ:** criado com Python 3.12.10. Atenção: `python` no PATH aponta para a 3.10.11, e `python3` aponta para o atalho da Microsoft Store, que não funciona. Use sempre `.\.venv\Scripts\python.exe`.
- **No PATH:** git 2.54.0, `py`, que abre o Python 3.12.10, e `wsl`.
- **Fora do PATH:** cmake, ninja e `cl`. Eles existem, mas só entram no PATH depois de rodar `vcvars64.bat` ou abrir o Developer PowerShell do VS 2022 Build Tools.
- **Não encontrados:** clang, llvm-readelf, pkg2zip, Vita3K e psvpfsparser. O Nativ traz o próprio decrypt, em `decrypt/vitadecrypt`.
- `.gitignore`: entraram `firmware/` e `tools/nativ/`.

## Semana 1 — CONCLUÍDA (2026-12-13) ✔
Relatório completo em `docs/analyze_PCSA00068.md`.
- **Tempos:** firmware 13 s, add 28 s, import 1 s, analyze 140 s. Todos com exit 0.
- **Firmware:** 3.74. O pack experimental foi gerado e a versão 1.00 foi reconhecida.
- **Main module:** `Sly4_Psp2_Disc_Ship`, com 35.967 funções e 30 bibliotecas importadas.
- **Cobertura estática dos imports:** 402/427, ou seja 94,1%. São 270 via HLE e 132 via módulos recompilados.
- **Sem implementação (25):** 13 de libsmart (provavelmente realidade aumentada com câmera), 8 de SceNpTus, `sceSysmoduleLoadModule` e `sceSysmoduleUnloadModule`, `sceCameraSetISO` e `sceCommonDialogSetConfigParam`.
- **Critério de saída da Semana 1 atingido.** O número de shaders e a cobertura real ficam para a Semana 3 (`gaps` e `recipes`).

## Semana 1 — comandos (PowerShell, dentro de `tools\nativ`)
```powershell
$py = '.\.venv\Scripts\python.exe'; $vr = '.\pipeline\vitarecomp.py'
$pkg = Get-ChildItem ..\..\pkg\*.pkg | Select-Object -First 1
function Stage($name, [string[]]$a) {
  $t = Measure-Command { & $py $vr @a 2>&1 | Tee-Object "..\..\logs\$name.log" }
  "$name`t$([int]$t.TotalSeconds)s`texit=$LASTEXITCODE" | Add-Content ..\..\logs\stage_times.tsv
}
Stage firmware @('firmware', '..\..\firmware\PSVUPDAT.PUP')
Stage add      @('add', $pkg.FullName, '--license', '..\..\pkg\rnVbfH43xwQ0AZ4UURQAA', '--no-build')
Stage import   @('import', 'PCSA00068')
Stage analyze  @('analyze', 'PCSA00068')
```
O `--no-build` separa os estágios, para que cada tempo seja medido sozinho. `recompile` e `build` ficam para a Semana 2.

## Semana 2 — bloqueio: toolchain do Windows
No Windows, o `runtime/build.py` compila **só com llvm-mingw**. O MSVC, o `cl` e o CMake não entram no build.
O script procura `ATIV_WIN_TOOLCHAIN` ou, se não houver, `tools\nativ\toolchain\`, e precisa de:
- `llvm-mingw\bin\x86_64-w64-mingw32-clang.exe` e `clang++.exe`, a versão para Windows (o Nativ fixa a 20261006, ucrt-x86_64);
- `SDL3\x86_64-w64-mingw32\` (SDL 3.4.16);
- `zlib\` e `ffmpeg\` (7.1.1), compilados com o próprio llvm-mingw.

Quem monta isso é o `runtime/platform/win/setup-toolchain.sh`, que roda só em host Linux ou macOS. Também dá para usar a pasta `toolchain/` que vem pronta no release do Nativ para Windows (`dev/windows-install.sh`).
**Caminho escolhido:** copiar o `toolchain\` do release do Nativ para Windows para `tools\nativ\toolchain\`.

## Fases 1–4 (fluxo real do Nativ)

### Fase 1 — Preparação
- Clonar o Nativ em `tools/nativ` e criar o `.venv` com `requirements.txt`.
- `vitarecomp firmware <PUP>`: feito. O PUP é a versão 3.74.
- `vitarecomp scan <pasta>`, depois `vitarecomp add <cópia>`, com a biblioteca em `dump/` ou `ATIV_DUMP`.
- Confirmar se o `add` aceita a licença com o nome atual ou se ela precisa se chamar `work.bin`.
- Registrar o SHA-256 do programa principal do jogo.
- **Saída:** jogo importado, com o hash do programa principal em `docs/`.

### Fase 2 — Análise
- `vitarecomp analyze PCSA00068`.
- **Saída:** relatório de módulos, imports e NIDs, com a contagem resolvido/stub/ausente e a lista de shaders, em `docs/analyze_PCSA00068.md`.

### Fase 3 — Title pack e recompilação
- Criar o esqueleto do pack em `overrides/`, seguindo a estrutura dos packs existentes.
- Rodar `vitarecomp recompile PCSA00068` e depois `vitarecomp build PCSA00068`.
- **Saída:** build compila, com a contagem de funções recompiladas e das que falham.

### Fase 4 — Execução e medição
- Rodar `vitarecomp run PCSA00068` e `vitarecomp check PCSA00068`.
- **Marcos:** o processo sobe → primeiro frame → menu → primeira fase.
- **Saída:** tempos, taxas e ponto de bloqueio, com logs em `logs/`.

## Spike de 3 semanas (gate de decisão)
| Semana | Escopo | Critério de saída |
|---|---|---|
| 1 | Fase 1 inteira e Fase 2 | `analyze` conclui; relatório de NIDs e shaders pronto |
| 2 | Fase 3 | `recompile` e `build` concluem, ou o bloqueio está documentado |
| 3 | Fase 4 e medição | O ponto mais distante alcançado está registrado, com as métricas |

**Perguntas que o gate responde:**
1. Até onde o Sly 4 sobe no Nativ?
2. Quais NIDs e shaders travam o avanço, e quantos são?
3. O esforço restante estimado cabe no cronograma?

**Regra:** se a resposta 3 for não, ativar o plano B.

## Plano B — Ratchet & Clank Trilogy (Vita)
Mantém o mesmo eixo de pesquisa e as mesmas métricas, com as Fases 1–4 aplicadas a outro título.
**Ainda não verificado:** o title ID local, se há pack do Nativ para esse jogo e se existe uma cópia legítima disponível.

## Bloqueios atuais
0. **Semana 2:** falta o toolchain llvm-mingw do Windows em `tools\nativ\toolchain\`. O MSVC não serve; ver a seção da Semana 2.
1. Shell do dispositivo indisponível, porque a virtualização está desligada na BIOS.
2. clang e llvm-readelf ausentes. Instalar só se o build do Nativ pedir.

## [2026-12-13 04:30] PHASE 0 — OK — inputs verified (logs/00_bootstrap.md): PKG 3507559088 B, SHA-256 36DA219C…031BAC85, licence 512 B, PUP 3.74, Nativ HEAD 1707e505.
## [2026-12-13 04:30] PHASE 1 — OK (cross-build) — game_host.exe built with llvm-mingw 23.1.3, exit 0, -O1 (logs/10_build.md). Windows-side python.exe/clang.exe NOT RUN: auto mode refused a job runner (DECISIONS.md D3).

## [2026-12-13 04:20] PHASE 2 — BLOCKED (NOT MEASURED) — game_host.exe cannot run in the Linux VM (no Wine, no root, no GPU); Wine download denied by auto mode (D6). Logs 20_run.md, 21_gaps.md, 22_shaders.md hold static facts and NOT MEASURED. tools/phase2_windows.ps1 prepared for the PC.
## [2026-12-13 04:20] PHASE 3 — GATE FAIL (not proven) — see docs/GATE_DECISION.md. 1 partial, 4 not measured.
## [2026-12-13 04:20] PHASE 4 — NOT STARTED — no Ratchet & Clank PKG, licence or verified US title ID.
## [2026-12-13 04:22] PHASE 3 — GATE FAIL (not proven), addendum — static call-site probe added (logs/21_gaps_static.md); runtime still NOT MEASURED.
## [2026-12-13 04:22] PHASE 2 — static only — libsmart.suprx holds 13/13 missing NIDs (logs/21_libsmart_static.md). Runtime still NOT MEASURED. Phase 4: US title ID NOT VERIFIED; EU page PCSF-00482 only.
## [2026-12-13 04:32] PHASE 2 — libsmart build OK (VM) — MODULES + libsmart: analyze/recompile/build exit 0, game_host.exe 103,005,184 bytes (logs/20_libsmart_build.md). Runtime still NOT MEASURED.
## [2026-12-13 04:32] PHASE 3 — GATE FAIL (not proven), final — 13/13 libsmart imports match exports (logs/21_libsmart_exports.md); 12 gaps left; runtime NOT MEASURED; stop reason in GATE_DECISION addendum 4.
## [2026-12-13 14:34] PHASE 2 — RUNNING (Wine in VM) — game_host.exe boots under Wine 11.23: 5 modules start, 300 frames, title screen. 22/22 shaders ok on the interpreter, 3 gaps hit in 61 frames. Gameplay not yet tried. (logs/20_run_retry1.md)
## [2026-12-13 14:38] PHASE 3 — GATE OPEN — boots to the title screen on soft and lavapipe GPU paths; gameplay not reachable in the VM (about 3.2 s per frame in the title scene, 180 s call cap). Needs the PC run for criterion 2.
## [2026-12-13 14:39] PHASE 3 — GATE CONDITIONAL PASS — 578/597 imports resolved (96.8%), 22/22 shaders on the title screen, no blocker in 300 frames, gameplay not measurable in the VM. Plan B inputs: PCSA00133, no PKG, no pack (logs/30_planb_inputs.md).
## [2026-12-13 14:39] PHASE 4 — NOT NEEDED — Wine ran; inputs recorded for later.

## [2026-12-13 18:11] PHASE 2 — RUN ON PC — 3601 frames, no crash; START works with a 40-frame hold; game reached "Want the full story?" and the prologue cutscene. 3 gaps hit, 0 new. Gameplay not yet (logs/20_win_run.md).

## [2026-12-13 18:20] PHASE 2 — PC probe 2 — 6001 frames, main menu reached and New Game started, prologue cutscenes through frame 6000; 0 new gaps, 71/71 shaders, no crash. Gameplay not yet (logs/20_win_run.md).

## [2026-12-13 18:33] PHASE 3 — GATE PASS — 20001 frames on the Windows PC, gameplay frames reached (Museum Heist), 578/597 imports (96.8%), 116/116 shaders, no blocker (docs/GATE_DECISION.md addendum 8).
## [2026-12-13 18:33] PHASE 4 — NOT NEEDED — gate passed; Plan B inputs kept in logs/30_planb_inputs.md.

## [2026-12-13 18:39] PHASE 3 — runner approved (D19): tools/runner.ps1 written, first job jobs/001_fps_probe.json queued, waiting for the user to start the runner on the Windows PC.

## [2026-12-13 19:24] PHASE 3 — job 001 (runner, D19) ok: 14000 frames at 29.97 fps mean (29.4 to 30.0 per 250 frames), 11 frames over 40 ms; autosave prompt reached at frame 13500; no new gaps (logs/23_fps.md).

## [2026-12-13 19:42] PHASE 3 — jogar.bat created at the project root: runs vitarecomp run PCSA00068 for manual play, copying a newer out\PCSA00068_libsmart build first.

## [2026-12-13 20:04] PHASE 3 — job 002 failed at frame 14200: missed function 0x8165924c (thumb). D20: reseed (analyze, recompile, build) queued as job 003.

## [2026-12-13 20:30] PHASE 3 — job 003 reseed ok (1491 s): new game_host.exe in out/PCSA00068_seed1. Next: job 004 replays the play probe on it.

## [2026-12-13 20:41] PHASE 3 — job 004 ok: 16400 frames on the reseeded build, free play reached (jump, double jump prompts, job failed and retry, coin), 29.97 fps mean, 0 crashes, no new stubs. Save/load still untested.

## [2026-12-13 20:50] PHASE 3 — job 005 ok: unpaced 67.6 fps mean in free play (about 2.2x the 30 fps cap), 0 crashes, same scenes as job 004. Next: F32M texture (stage C).

## [2026-12-13 21:13] PHASE 3 — jobs 010 to 013: save written at the autosave (kept in out/saves/autosave1) and loaded through the Load Game menu into free play by frame 1250. Audio: 43 s WAV with real signal (job 007). F32M: no artifact seen, cause unknown (D23). Next: stress run from the load.

## [2026-12-13 21:22] PHASE 3 — job 014 ok: 21901 frames of seeded random play from the loaded save, 0 crashes, no new stubs, 75.9 fps mean unpaced. Next: tools/phase2_play_manual.ps1 for the user.

## [2026-12-13 21:23] PHASE 3 — stop: criteria met or reported with limits (addendum 9). Waiting for the user to play with tools/phase2_play_manual.ps1.

PHASE 3 — resumed after the stop hook (D27 to D30): F32M decoded as F32 and kept (build out\PCSA00068_f32m, rollback out\PCSA00068_seed1); stress and pause-menu save verified on it; touch and Binocucom not shown to work; objectives and the 16 stubs need manual play.

PHASE 3 — round two (D31): first objective and tutorial steps advance, Cross-Save and AR menus handled offline (1 of 16 stubs called), real audio device 90 s at 30 fps, play_manual now on f32m. Not shown: Binocucom, next mission step, sound heard. Waiting for the user to play.

PHASE 3 — round three (D32): F32M closed in practice (decoded, inside noise); scripted touch confirmed delivered, Binocucom still not opened. Waiting for the user to play (tools\phase2_play_manual.ps1 -WithSave).

PHASE 3 — stop by rule (c) (D33): Binocucom and rear touchpad untriggered after five jobs. Waiting for the user to play.

- Goal "Binocucom front touch, lighting and VFX" (D34, D35): quick-tap hotkey F3/L3 built (out\PCSA00068_hotkey, smoke exit 0), F32M textures read zero and have no writer; the dark-quad artifact is not reproduced yet. See logs/58_binocucom_vfx.md.
