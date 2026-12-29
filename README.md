Test branch for one Wine change: filling the second import table of ARM64EC
programs when they are loaded. Without it, x64 code inside an ARM64EC program
crashes as soon as it calls Windows through that table.

`build.sh` uses Aurora's Proton recipe and its pinned sources, and builds only
`ntdll.dll`. `test/` is a small program that makes such calls.

Nothing here is a release.
