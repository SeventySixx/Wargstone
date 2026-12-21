# Decompiled code (functional decompilation)

## Conventions
- Modern C++; one file per class; class names are the original ones (RTTI).
- Identifiers and comments in English.
- Every reconstructed function gives its address of origin and a state:
  - `[Hypothesis]`: reconstruction not yet checked against the disassembly;
  - `[Read]`: compared with the disassembly;
  - `[Verified]`: compared with the running game (PCSX2).
- Method and field names are reconstructed, unless stated otherwise, and justified in the comment.
- No PS2 dependencies in the game logic; no porting code.
- Every reconstructed behaviour has an automated test in `tests/`.
- It is rewritten code: no decompiler listings, scripts or data of the game are copied into the repository.

## Verification in PCSX2
Which functions to check: verification by sampling (`docs/public/TECHNICAL_NOTES.md`, section 1).
The values in memory are observed before and after an action and compared with the reconstructed code.
The procedure is in `docs/public/TECHNICAL_NOTES.md`, section 7 (PCSX2 with DebugServer): write watchpoint, instruction, values and
callers. The value shown on screen is noted by whoever plays; without it, only the write is verified.
