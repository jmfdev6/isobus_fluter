# Cabine ISOBUS em Flutter

Como rodar os apps Flutter e fazê-los conversar numa rede CAN virtual (`vcan0`), do Linux limpo até ver as mensagens na rede. Testado no Ubuntu 22.04 e mais novos.

!!! tip "Com pressa?"
    Os passos 1 a 6 cabem em dois comandos, depois do `git clone` do passo 3:
    ```bash
    ./demo.sh instalar     # passos 1, 2, 4 e 5 (pede a senha)
    ./demo.sh iniciar      # passos 6, 7, 8 e 9
    ```
    Para desligar: `./demo.sh parar`.

## 1. Instalar os programas do sistema

```bash
sudo apt update
sudo apt install -y git curl build-essential cmake ninja-build pkg-config libgtk-3-dev can-utils
```

## 2. Instalar o Flutter

O projeto usa o Flutter **3.47.9**. O jeito mais fácil é o [mise](https://mise.jdx.dev), que baixa a versão certa só para esta pasta:

```bash
curl https://mise.run | sh
echo 'eval "$(~/.local/bin/mise activate bash)"' >> ~/.bashrc
```

**Feche e abra o terminal** para o comando `mise` funcionar.

## 3. Baixar o projeto

```bash
git clone --recurse-submodules https://github.com/jmfdev6/isobus_fluter.git
cd isobus_fluter
mise trust && mise install      # baixa o Flutter 3.47.9 (~1 GB, só na primeira vez)
flutter --version               # confira: Flutter 3.47.9
```

O `--recurse-submodules` baixa junto a AgIsoStack++, em `third_party/`.

## 4. Compilar a parte em C++

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Na primeira vez leva alguns minutos. No fim, a pasta `build/` tem:

| Arquivo | O que é |
|---|---|
| `libagiso.so` | a biblioteca que os apps Flutter chamam pelo Dart FFI |
| `seeder` | a plantadeira |
| `trator` | um trator que anda sozinho (opcional, passo 9) |

## 5. Compilar os apps Flutter

```bash
(cd apps/cabine && flutter build linux --release)
(cd apps/simulador && flutter build linux --release)
```

## 6. Criar a rede CAN virtual

```bash
./scripts/setup_vcan.sh
```

Ele pede a senha e cria a `vcan0`. Deu certo se terminar com `OK: vcan0 pronta`. A rede some quando você desliga o computador: depois de reiniciar, rode de novo.

## 7. Abrir a cabine

```bash
./apps/cabine/build/linux/x64/release/bundle/cabine
```

A janela abre esperando um implemento na rede. Deixe aberta.

## 8. Ligar a plantadeira

Num **segundo terminal**, na pasta do projeto:

```bash
cd build && ./seeder --interface vcan0
```

Ela tem que rodar de dentro de `build/`, onde está o arquivo da tela dela. Em poucos segundos a **tela da plantadeira aparece na cabine**. Alguns segundos depois, ela se conecta ao Task Controller.

!!! warning "A ordem importa"
    Primeiro a cabine, depois a plantadeira. Se fechar a cabine, feche e abra a plantadeira de novo.

## 9. Ligar o trator (o simulador)

Num **terceiro terminal**:

```bash
./apps/simulador/build/linux/x64/release/bundle/simulador
```

Clique na janela do simulador e dirija:

| Tecla | Faz |
|---|---|
| **W** / **S** | acelera / freia |
| **A** / **D** | vira para a esquerda / direita |
| **C** | troca a câmera |

Com o trator andando, olhe a cabine: a taxa muda conforme a zona do talhão e as seções desligam fora da área e onde já foi plantado.

??? note "Sem dirigir: o trator automático"
    Em vez do simulador dirigível, rode o trator que anda sozinho e abra o simulador só para assistir:
    ```bash
    ./build/trator --interface vcan0 --kmh 8
    ./apps/simulador/build/linux/x64/release/bundle/simulador --ouvinte
    ```

## 10. Ver as mensagens na rede

Num quarto terminal:

```bash
candump vcan0
```

Cada linha é uma mensagem CAN: `vcan0  <ID>  [8]  <dados>`. Os dois últimos dígitos do ID dizem **quem mandou**:

| Final do ID | Quem |
|---|---|
| `…81` | a cabine |
| `…80` | a plantadeira |
| `…01` | o trator (simulador ou `build/trator`) |

Por exemplo, `18EEFF81` é a cabine anunciando o endereço dela na rede, e `0CF00401` é o trator mandando a rotação do motor.

## Desligar

Feche as janelas e aperte **Ctrl+C** nos terminais. Para apagar a rede virtual:

```bash
./scripts/teardown_vcan.sh
```
