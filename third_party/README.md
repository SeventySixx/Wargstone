# Codice di terze parti

## Lua 5.0.2
- Origine: https://www.lua.org/ftp/lua-5.0.2.tar.gz
- SHA-256 dell'archivio: `a6c85d85f912e1c321723084389d63dee7660b81b8292452b190ea7190dd73bc`
  (coincide con quello pubblicato su lua.org).
- Licenza MIT: `lua-5.0.2/COPYRIGHT`.
- Contenuto: `include/`, `src/` e `src/lib/` senza modifiche; non copiati interpreti, test e script di build.
- Configurazione (in `CMakeLists.txt`): `lua_Number` è `float`.
