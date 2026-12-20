# Interface localization

- When adding or changing visible text in this port, update the English source and every supported locale in the same change. This includes menu labels, controller hints, help text, and messages shown during play.
- Preserve existing translations from the base port. Leave intentionally English text from the base port and text embedded in artwork as supplied.
- Use `src/lang_en.inc` and `tools/lang/*.txt` for translations. Keep existing entry numbers stable by appending new entries. Regenerate the tables with `python tools/lang_tables.py armar` and validate them with `python tools/check_lang.py`.
- Preserve format placeholders and check that longer translations fit the handheld UI. Keep English as the default for fresh installations, preserve the saved language on updates, and keep the English LANGUAGE label visible in other languages.

## Build verification
For each build, run scripts/check-startup.py against a fresh native binary from the same sources before packaging, installing or publishing. For local Zig builds use scripts/build-checked.ps1 with the matching response files. For CMake set D2_TEST_DATA to the local game directory. A missing test run or failure blocks distribution. Never package personal game data or saves. The LAN check is a two-process loopback test, not a physical handheld test.
