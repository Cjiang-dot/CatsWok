# CatsWok agent instructions

These instructions apply throughout the repository to GPT-6.2 series coding agents.

## Git workflow

- Work on the branch selected by the user. Check the current branch and working tree before editing. If the intended branch is unclear, ask which branch to use.
- Creating, deleting, or merging a branch requires a second confirmation from the user. State the exact operation and branch names, then wait for confirmation before running it. Use `feat/<topic>` or `fix/<topic>` for every new branch.
- Push only when the user explicitly requests it. Any force operation, including `--force`, `-f`, and `--force-with-lease`, also requires a second confirmation for the exact command and target.
- Commit each independent feature or fix as soon as it is implemented and verified. Review the staged diff and include only the changes for that unit of work.
- Write the entire commit message on one line in English using `type: summary`. Use `feat:` for features, `fix:` for fixes, and `ai:` for changes to agent instructions or AI tooling, including `AGENTS.md`. For example, `fix: restore saved window position`.
- Apply the `no-negative-echo` skill (`~/.agents/skills/no-negative-echo/SKILL.md`) to every commit message. Describe the accepted result from the staged diff. Mention a discarded alternative only if the reader needs it to understand an actual change or an explicitly requested comparison.

## Documentation

- Change `README.md` or anything under `docs/` only when the user directly requests that documentation change.

## Local agent instructions

- Read the repository-root [AGENTS.local.md](AGENTS.local.md) when it exists.
- Agents may create and update `AGENTS.local.md` to record local operating notes and machine-specific development details. Keep the file out of Git.

## Code and tests

- Prefer system APIs or a small project-owned implementation. Add a third-party dependency only when the required functionality warrants it.
- Preserve compatibility with older supported OS and SDK versions where practical. Guard newer SDK symbols at compile time when needed, check API availability at runtime, and provide a fallback where feasible.
- Give each player-facing message a stable UUID in `src/core/messages.h`. Store complete messages in flat `strings/<language-tag>.yaml` catalogs. Use numbered placeholders such as `{0}` for values that translators may need to reorder.
- Keep `en-US` complete and embed every catalog in both editions at build time. Follow the user's OS display-language preferences and resolve missing translations per UUID through nearby variants, including `zh-CN` for Traditional Chinese, with `en-US` as the final fallback.
- Place all persistent test cases in `test/`. Keep one-off probes, temporary test cases, and their outputs in `.artifacts/`.

## File tracking

- Ignore new files and directories by default. Add an exception to the root `.gitignore` only when the user explicitly asks to track a particular file or directory.
- Scope each exception to the requested path. For a nested file, allow traversal of its parent directories while keeping sibling files ignored.
- Write final build products under the repository-root `build/` directory and keep the entire directory ignored by Git.
- Store all temporary files created by agents under the repository-root `.artifacts/` directory. Keep that directory and its contents ignored even when adding new tracking exceptions.
