## What and why

<!-- What this changes and why. Link the issue if there is one: Fixes #123 -->

## Screenshots

<!-- For visual changes: before and after previews (CI uploads them as an artifact on every pull request). -->

## Checklist

- [ ] Builds and passes the tests (`build.cmd`, or `ctest` in a CMake build)
- [ ] New or changed components follow shadcn/ui's sizes and tokens; the shadcn source is linked above
- [ ] Tests added or updated in `tests/tests.cpp`
- [ ] Previews rendered and `docs/components.json` updated, if a component was added or changed
- [ ] `python -I scripts/gen_docs.py` run, if components, header comments or docs pages changed
- [ ] `CHANGELOG.md` updated under `Unreleased`
