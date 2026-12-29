Test branch for two Wine changes in Aurora's Proton (ARM64EC only):

- `wine-arm64ec-auxiliary-iat.patch` fills the second import table of ARM64EC
  programs when they are loaded. Without it, x64 code inside an ARM64EC program
  crashes as soon as it calls Windows through that table.
- `wine-arm64ec-padded-import-jumps.patch` lets ARM64EC code call functions that
  kernel32 passes on to kernelbase without going through the emulator. Aurora
  puts padding in front of these jumps so that they don't look like hooks, and
  Wine's check for x64 code didn't look past it.

`build.sh` uses Aurora's Proton recipe and its pinned sources, and builds only
`ntdll.dll`. `test/` is a small program that makes such calls and times them.

Nothing here is a release.
