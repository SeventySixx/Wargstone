# Real-ESRGAN (facoltativo, per i fondi rimasterizzati)

I file dello strumento non sono nel repository: `tools/package.py` li prende dal rilascio ufficiale (controllandone lo
SHA-256) e li mette nel pacchetto, in `upscaler/`, insieme a queste licenze.

- `realesrgan-ncnn-vulkan.exe`: MIT; dal rilascio v0.2.5.0 di Real-ESRGAN.
- Modello `realesrgan-x4plus`: Real-ESRGAN, BSD a 3 clausole.
- ncnn (BSD a 3 clausole, con i componenti elencati nel suo file) e libwebp (BSD a 3 clausole), compresi nel programma.
- glslang (licenze permissive elencate nel suo file), compreso nel programma; testo dal ramo `main` di
  KhronosGroup/glslang.
- `vcomp140.dll`: libreria di Microsoft (ridistribuibile di Visual C++, versione di rilascio). Resta soggetta alla licenza
  Microsoft e non è coperta dalla licenza MIT di questo progetto. Non distribuire `vcomp140d.dll`.
