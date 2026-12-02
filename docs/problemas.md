# Se der errado

| O que aparece | O que fazer |
|---|---|
| `flutter: command not found` | Feche e abra o terminal (passo 2). Na pasta do projeto, rode `mise install`. |
| A pasta `third_party/AgIsoStack-plus-plus` está vazia, ou o `cmake` dá erro | `git submodule update --init --recursive` |
| O `flutter build` reclama de GTK | `sudo apt install libgtk-3-dev ninja-build pkg-config` |
| `não achei a libagiso.so` | Faltou o passo 4. Rode os apps a partir da pasta do projeto. |
| `modprobe: FATAL: Module vcan not found` | `sudo apt install linux-modules-extra-$(uname -r)` e rode `./scripts/setup_vcan.sh` de novo. No WSL2, o kernel padrão não tem `vcan`. |
| `não consegui abrir vcan0` / `agiso_start falhou` | A rede não existe: rode `./scripts/setup_vcan.sh` (some ao reiniciar o computador). |
| O app Flutter fecha logo ao abrir (Ubuntu 25.04+ com Wayland) | Abra com `GDK_BACKEND=x11` na frente do comando. O `./demo.sh` já faz isso sozinho. |
| `Failed to load object pool from BasePool.iop` | Rode a plantadeira de dentro de `build/`: `cd build && ./seeder --interface vcan0` |
| A tela da plantadeira não aparece ou fica travada | Abra a cabine primeiro e depois a plantadeira. Fechou a cabine? Reinicie a plantadeira também. |
| Alarme "Machine Speed Not Detected" | Falta o trator: abra o simulador e acelere (passo 9). |
| O trator não anda | Clique na janela do simulador e segure **W**. |
| Dois tratores, o 3D pulando | Rode só um: o simulador dirigível **ou** o `./build/trator`. |
| `candump: command not found` | `sudo apt install can-utils` |

Não resolveu? Abra uma [issue](https://github.com/jmfdev6/isobus_fluter/issues) contando o passo em que parou e colando a mensagem de erro.
