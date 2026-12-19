# Codice di terze parti

## Lua 5.0.2
- Origine: https://www.lua.org/ftp/lua-5.0.2.tar.gz
- SHA-256 dell'archivio: `a6c85d85f912e1c321723084389d63dee7660b81b8292452b190ea7190dd73bc`
  (coincide con quello pubblicato su lua.org).
- Licenza MIT: `lua-5.0.2/COPYRIGHT`.
- Contenuto: `include/`, `src/` e `src/lib/` senza modifiche; non copiati interpreti, test e script di build.
- Configurazione (in `CMakeLists.txt`): `lua_Number` è `float`.

## SDL 3
- Solo il testo della licenza (`SDL3/LICENSE.txt`, dal pacchetto 3.4.22): la libreria sta fuori dal repository.

## llvm-mingw
- Solo i testi delle licenze (`llvm-mingw/`), copiati dal toolchain (clang 23.1.6): le librerie C e C++ finiscono
  dentro l'eseguibile. `LICENSE-LLVM.txt` è il `LICENSE.TXT` del toolchain, gli altri vengono da
  `x86_64-w64-mingw32/share/mingw32/`.

## Real-ESRGAN
- Solo i testi delle licenze: vedi `realesrgan/README.md` e `../THIRD_PARTY_LICENSES.md`.
