# Security policy

## Supported versions

shadcn-vi is a header-only UI library. Fixes go into the latest release; older releases are not patched.

| Version | Supported |
|---|---|
| 1.x (latest) | Yes |
| < 1.0 | No |

## Reporting a vulnerability

Report it privately through GitHub: open the repository's **Security** tab and choose
**Report a vulnerability** (<https://github.com/dazacode/shadcn-vi/security/advisories/new>). Please do not open a
public issue.

Include what you found, the affected header and version or commit, and steps or code to reproduce it. You will get a
reply within 7 days. Once a fix is ready, we publish it with an advisory that credits you, unless you prefer
otherwise.

## Scope

In scope: memory-safety bugs, out-of-bounds reads or writes, unbounded resource use or path handling problems in
the library's own code. Examples are text measurement and truncation, the DirectWrite worker (`text_dwrite.hpp`),
`Ui::Init` writing textures, and `LoadTexture`.

Out of scope: problems in ScriptHook VI itself (report those to
[modpapi/scripthook-vi](https://github.com/modpapi/scripthook-vi)), in the game, or in a mod that uses shadcn-vi.
