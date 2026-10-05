# Peltier Temperature Controller: firmware

This folder is the **code** (STM32 NUCLEO-G491RE, bare-metal C, CMake + Ninja). Everything else about the project lives in Aniket's Obsidian vault:

- **Rules, session commands and process:** `~/AIOS/03 Projects/Peltier Temperature Controller/CLAUDE.md`. Read it at the start of every session and follow it.
- **Start here for status:** `~/AIOS/03 Projects/Peltier Temperature Controller/00 Overview/(C) Peltier Controller Hub.md`
- **Build and flash commands:** `~/AIOS/03 Projects/Peltier Temperature Controller/COMMANDS.md`
- **Concepts** (shared with his courses): `~/AIOS/00 Notes/Concepts/`

Session phrases: **"start peltier session"**, **"end peltier session"**, "where am I?", "quiz me on <concept>", "log this session". Their steps are in the vault rules above.

The vault notes are the only project log. `PLAN.md`, `PROGRESS.md`, `LEARN.md` and `LEARN.html` here are archived (2026-10-04); don't update them. When code changes, update the matching note in the vault's `03 Firmware/` in the same session.

**Git:** this folder is a git repo (build output is ignored). Commit whenever a step works, with a message like `Stage 2: read DS18B20 temperature over UART`. Before risky changes, check `git status` is clean so the change can be undone with `git restore`. After committing, `git push` to GitHub (private repo `Itsryuma/Peltier-Temperature-Control`); if the push needs a login, ask Aniket to click the sync icon next to **main** in the status bar. Never force-push or rewrite history.
