# Peltier Temperature Controller: firmware

This folder is the **code** (STM32 NUCLEO-G491RE, bare-metal C, CMake + Ninja). Everything else about the project lives in Aniket's Obsidian vault at `~/AIOS`. The project's rules, session commands and current status are imported on the next line, so they load at the start of every session here. `~/AIOS` is an allowed folder (`.claude/settings.json`).

@~/AIOS/03\ Projects/Peltier\ Temperature\ Controller/CLAUDE.md

## Working from this folder
- **Status details:** read the hub (`~/AIOS/03 Projects/Peltier Temperature Controller/00 Overview/(C) Peltier Controller Hub.md`) and the last rows of `00 Overview/(C) Timeline.md` before planning or writing code.
- **Build and flash commands:** `~/AIOS/03 Projects/Peltier Temperature Controller/COMMANDS.md`.
- **Concepts** (shared with his courses): `~/AIOS/00 Notes/Concepts/`.
- **Session phrases:** "start peltier session", "end peltier session", "where am I?", "quiz me on <concept>", "log this session". Their steps are in the imported rules.
- **Never suggest ending a session.** Aniket decides when a session ends and says so. Don't recommend stopping or wrapping up, and don't prompt him to say "end session", however late or long it gets.
- **Progress goes back to the vault.** The vault notes are the only project log. When code changes, update the matching note in the vault's `03 Firmware/` in the same session, then set `synced` and `synced_commit` on `~/AIOS/00 Notes/Sources/(C) Source - Peltier firmware repo.md`. When he says he has to stop, run the "end peltier session" steps from the imported rules.
- `PLAN.md`, `PROGRESS.md`, `LEARN.md` and `LEARN.html` here are archived (2026-10-04); don't update them.

**Git:** this folder is a git repo (build output is ignored). Commit whenever a step works, with a message like `Stage 2: read DS18B20 temperature over UART`. Before risky changes, check `git status` is clean so the change can be undone with `git restore`. After committing, `git push` to GitHub (private repo `Itsryuma/Peltier-Temperature-Control`); if the push needs a login, ask Aniket to click the sync icon next to **main** in the status bar. Never force-push or rewrite history.
