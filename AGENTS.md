# Agent Instructions (`AGENTS.md`)

All AI coding agents working in this repository must follow these permanent rules:

1. **Read `PROJECT_RULES.md` first** before making any changes.
2. **Keep private working material out of Git.** Never commit anything in `private/`, `research/`, `third_party/`, or temporary artifacts.
3. **Update `.gitignore`** whenever new private artifact categories are introduced, and verify with `git check-ignore` and `git status`.
4. **Inspect licenses before using upstream source.** Never copy GPL/LGPL or incompatible code into the production tree.
5. **Never count generators as decoders** (e.g., Zint is a generator, not a decoder).
6. **Never count enum names or README entries as proven implementations.** A symbology is supported only when independent test vectors pass.
7. **Separate image detection from barcode decoding.** Document both independently.
8. **Implement original native C/C++ decoder code** in `src/` with documented provenance.
9. **Use CMake** for the production library.
10. **Preserve the stable C API** in `include/barcode/`.
11. **Run local tests** before completing work.
12. **Require GitHub Actions CI** for all production changes.
13. **Never hide failing CI tests** or mark required jobs optional.
14. **Never claim unsupported formats work** without independent evidence.
15. **Never access or modify QRNova.**
