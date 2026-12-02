# Cabine ISOBUS em Flutter

[![CI](https://github.com/jmfdev6/isobus_flutter/actions/workflows/ci.yml/badge.svg)](https://github.com/jmfdev6/isobus_flutter/actions/workflows/ci.yml)
[![Documentação](https://img.shields.io/badge/docs-GitHub%20Pages-blue.svg)](https://jmfdev6.github.io/isobus_flutter/)
[![Licença: MIT](https://img.shields.io/badge/licen%C3%A7a-MIT-green.svg)](LICENSE)

**O computador de bordo de um trator, feito em Flutter, rodando no seu notebook. Não precisa de trator nenhum.**

Este projeto foi apresentado ao vivo no **DevFest Cerrado Nortão 2026**. Ele é aberto (open source): qualquer pessoa pode baixar, rodar, estudar e melhorar.

![A cabine ISOBUS: a tela da plantadeira, com a seção 6 cortada pelo TC na sobreposição](docs/imagens/cabine.png)

A cabine (a tela do trator). O Task Controller manda a taxa da zona (16 mil/ha) e corta a seção 6, que passaria sobre o que já foi plantado. A tela no meio ("Seeder Example") é a do [`seeder_example`](https://github.com/Open-Agriculture/AgIsoStack-plus-plus/tree/main/examples/seeder_example) da AgIsoStack++: o implemento a manda pela rede e a cabine desenha.

> 📘 **Quer os detalhes técnicos?** A documentação completa (arquitetura, mensagens CAN, algoritmos) está em **<https://jmfdev6.github.io/isobus_flutter/>**. Este README é o guia para começar.

---

## Rodar em 4 comandos

Num **Linux** (Ubuntu 22.04 ou mais novo), abra um terminal (**Ctrl + Alt + T**) e cole um comando de cada vez:

```bash
git clone --recurse-submodules https://github.com/jmfdev6/isobus_flutter.git
cd isobus_flutter
./demo.sh instalar
./demo.sh iniciar
```

| Comando | O que acontece | Quanto demora |
|---|---|---|
| `git clone ...` e `cd ...` | baixa o projeto e entra na pasta | 1 minuto |
| `./demo.sh instalar` | pede a **sua senha** (ao digitar, nada aparece, é normal), instala os programas, baixa o Flutter certo e compila tudo. **Só na primeira vez.** | 15 a 30 minutos ☕ |
| `./demo.sh iniciar` | cria a rede CAN virtual e abre **duas janelas**: a **Cabine ISOBUS** e o **Simulador do trator** | 15 segundos |

✅ **Deu certo se** as duas janelas abrirem. Elas abrem uma em cima da outra: arraste uma para o lado. A tela da plantadeira (*Seeder Example*) aparece na cabine depois de uns 10 segundos.

**Agora dirija:** clique na janela do simulador e aperte **W** para acelerar, **A** e **D** para virar. Na cabine, veja os funis da plantadeira ligando e desligando sozinhos.

**Para desligar:** `./demo.sh parar`. Nas próximas vezes, basta `cd isobus_flutter` e `./demo.sh iniciar`.

> 💡 Para colar no terminal, use **Ctrl + Shift + V**.
>
> 🪟 **Windows?** Use o [WSL2](https://learn.microsoft.com/pt-br/windows/wsl/install) com Ubuntu e siga os mesmos comandos. 🍎 **Mac?** Não funciona: o macOS não tem rede CAN virtual.
>
> Precisa de uns **10 GB** livres e de internet na primeira vez. Não precisa saber programar.

### Só quer assistir?

```bash
./demo.sh iniciar --automatico
```

Ninguém dirige: o trator anda sozinho pelo campo e você só assiste. Bom para deixar rodando num telão.

---

## Sumário

- [Rodar em 4 comandos](#rodar-em-4-comandos)
- [Como dirigir o trator](#como-dirigir-o-trator)
- [Outras coisas para testar](#outras-coisas-para-testar)
- [Se der errado](#se-der-errado)
- [O que é isso, em palavras simples](#o-que-é-isso-em-palavras-simples)
- [Instalar sem o demo.sh](#instalar-sem-o-demosh)
- [Glossário](#glossário)
- [Como o código está organizado](#como-o-código-está-organizado)
- [Como contribuir](#como-contribuir) · [Licença](#licença) · [Créditos](#créditos)

---

## Como dirigir o trator

Clique na janela do simulador antes, para o teclado ir para ela.

| O que fazer | Tecla | Na tela |
|---|---|---|
| acelerar | **W** ou ↑ | — |
| frear | **S**, ↓ ou espaço | — |
| virar o volante | **A** / **D** ou ← / → | arraste o volante desenhado |
| acelerador de mão (fica ligado sozinho) | **E** põe, **Q** tira | a alavanca "acelerador" |
| frente / ré (com o trator parado) | **R** | botão F → R |
| trocar a câmera (cabine, atrás, de cima) | **C** | botões no canto |

---

## Outras coisas para testar

| Comando | O que faz |
|---|---|
| `./demo.sh status` | mostra o que está ligado. |
| `./demo.sh testar` | roda todos os testes automáticos (leva uns 3 minutos e termina com `tudo certo`). |
| `./demo.sh rede` | abre um terminal "dentro" da rede da demo; lá, `candump vcan0` mostra as mensagens passando. |

Os registros de cada programa ficam na pasta `.demo/` (por exemplo, `.demo/cabine.log`).

---

## Se der errado

| O que aconteceu | O que fazer |
|---|---|
| `./demo.sh: Permissão negada` | Rode `chmod +x demo.sh scripts/*.sh` e tente de novo. |
| `falta o cmake` (ou `git`, `pkg-config`) | Rode `./demo.sh instalar`. |
| `falta o Flutter` / `flutter: command not found` | Rode `./demo.sh instalar`. O comando `flutter` solto só funciona num terminal aberto depois da instalação; o `./demo.sh` funciona sempre. |
| `iniciar` pediu a senha | Normal no Ubuntu 24.04: ele não deixa criar a rede virtual sem senha, e o `./demo.sh` cria com `sudo`. |
| `Module vcan not found` (comum no WSL) | O seu Linux não tem a rede CAN virtual. No Ubuntu: `sudo apt install linux-modules-extra-$(uname -r)`. No WSL, é preciso um kernel com `vcan` ([detalhes na documentação](https://jmfdev6.github.io/isobus_flutter/problemas/)). |
| `a plantadeira não conectou ao TC` | Rode `./demo.sh parar` e `./demo.sh iniciar` de novo. Se repetir, veja o fim de `.demo/cabine.log`. |
| A tela da plantadeira ficou estranha (switches não mudam) | `./demo.sh parar` e `./demo.sh iniciar`. A cabine e a plantadeira precisam ligar juntas, nessa ordem. |
| O trator não anda | Clique na janela do simulador e aperte **W** (ou **E**, o acelerador de mão). |
| O 3D aparece em branco | Confira se está usando o Flutter do projeto: `./demo.sh preparar` de novo. |
| Quero plantar o campo de novo do zero | `./demo.sh iniciar` de novo (no simulador, o botão **replantar** limpa só o chão dele). |

Não resolveu? Abra uma [issue](https://github.com/jmfdev6/isobus_flutter/issues) contando o que fez e colando a mensagem de erro. A [lista completa de problemas](https://jmfdev6.github.io/isobus_flutter/problemas/) está na documentação.

---

## O que é isso, em palavras simples

Um trator moderno não é só motor e rodas. Dentro dele há vários pequenos computadores: o do motor, o do GPS, o da plantadeira que ele puxa... E eles **conversam entre si por um fio**, o tempo todo, como um grupo de mensagens.

- Esse "fio de conversa" se chama **rede CAN**.
- A "língua" que tratores e máquinas agrícolas de marcas diferentes usam nessa conversa se chama **ISOBUS** (é uma norma internacional, a ISO 11783).
- Na cabine fica uma **tela** (o "monitor" do operador). É por ela que o operador vê e comanda a plantadeira.

Este projeto é essa **tela da cabine**, feita com **Flutter** (a ferramenta do Google para criar apps). Para você não precisar de um trator de verdade, o projeto também cria:

- uma **rede CAN de mentira** (virtual) dentro do seu computador;
- uma **plantadeira de mentira**, que entra na rede e manda a tela dela para a cabine;
- um **trator de mentira em 3D**, que você dirige pelo teclado. Ele manda a posição do GPS para a cabine, como um trator real.

A cabine então faz o que um monitor agrícola de verdade faz: mostra a tela da plantadeira, **escolhe quanta semente plantar em cada parte do campo** (seguindo um mapa) e **desliga as partes da plantadeira** que passariam por cima do que já foi plantado. Isso evita desperdício de semente.

## O que você vai ver funcionando

- 🖥️ **A tela da plantadeira** dentro do app: botões, medidor de velocidade, funis verdes (plantando) ou vermelhos (desligados).
- 🌱 **O Task Controller trabalhando**: a taxa muda sozinha conforme a zona do campo (TC-GEO) e as seções cortam na cabeceira e onde já foi plantado (TC-SEC).
- 🚜 **O simulador**: você dirige o trator e planta o campo, vendo a semente cair no chão em 3D.


---

## Instalar sem o demo.sh

O `./demo.sh instalar` faz isto, na ordem. Se preferir fazer à mão (ou não usa Ubuntu):

1. Programas do sistema: `sudo apt install -y git curl build-essential cmake ninja-build pkg-config libgtk-3-dev can-utils`
2. O Flutter **3.47.9**: pelo [mise](https://mise.jdx.dev) (`curl https://mise.run | sh`; o `mise.toml` do projeto escolhe a versão) ou instalado do jeito tradicional.
3. Compilar tudo: `./demo.sh preparar`.

O passo a passo de cada parte, sem script nenhum, está no [roteiro da palestra](https://jmfdev6.github.io/isobus_flutter/palestra/).

---

## Glossário

| Termo | Em palavras simples |
|---|---|
| **CAN** | O "fio de conversa" entre os computadores de um veículo. Cada mensagem é curtinha (8 bytes). |
| **vcan0** | Uma rede CAN de mentira, dentro do Linux, para testar sem hardware. |
| **ISOBUS** (ISO 11783) | A "língua comum" das máquinas agrícolas: um trator de uma marca entende a plantadeira de outra. |
| **J1939** | A norma de caminhões em que o ISOBUS se baseia (endereços, mensagens do motor). |
| **ECU** | Cada computador da rede (o motor, o GPS, a plantadeira, a cabine). |
| **VT** (Terminal Virtual) | A tela da cabine. A plantadeira manda o "desenho" da tela dela, e o VT mostra. |
| **TC** (Task Controller) | O "gerente de tarefas" da cabine: manda a plantadeira aplicar tal taxa, ligar ou desligar seções. |
| **Seção** | Um pedaço da plantadeira que liga e desliga separado (aqui são 6). |
| **Taxa** | Quanta semente por hectare (por exemplo, 16 mil sementes/ha). |
| **Talhão** | Um pedaço de lavoura com contorno definido. |
| **Prescrição** (mapa de prescrição) | O mapa que diz qual taxa usar em cada parte do talhão. |
| **Mapa de aplicação** | O mapa do que foi feito de verdade: onde e quanta semente caiu. |
| **TC-GEO** | A cabine troca a taxa sozinha conforme o GPS e o mapa de prescrição. |
| **TC-SEC** | A cabine desliga sozinha as seções que sairiam do talhão ou passariam no já plantado. |
| **NMEA 2000** | O jeito padrão de o GPS mandar a posição pela rede CAN. |
| **UTM** | Um jeito de escrever coordenadas em metros, em vez de graus. |
| **Flutter / Dart** | A ferramenta do Google para criar apps, e a linguagem dela. |
| **FFI** | O jeito de o Dart chamar código escrito em C/C++. |
| **AgIsoStack++** | A biblioteca aberta em C++ que "fala ISOBUS". Este projeto a usa por baixo. |

---

## Como o código está organizado

```
apps/cabine/       o app da cabine (Flutter): tela do VT e TC
apps/simulador/    o simulador 3D (Flutter): física e volante
pacotes/agiso/     a ponte Dart ↔ C, o talhão e o TC automático
pacotes/cena/      os modelos 3D e o mapa, usados pelos dois apps
nativo/            a parte em C++: a ponte com a AgIsoStack++, o trator e a plantadeira
scripts/           a rede virtual e os testes automáticos
ferramentas/       os scripts que geram os modelos 3D (e o original CC0 do trator)
demo.sh            prepara, liga, desliga e testa tudo
```

Quer entender como as peças conversam? Comece pela [arquitetura](https://jmfdev6.github.io/isobus_flutter/arquitetura/). Para refazer a palestra passo a passo, sem o `demo.sh`, siga o [roteiro da palestra](https://jmfdev6.github.io/isobus_flutter/palestra/).

---

## Como contribuir

Contribuições são bem-vindas, principalmente de quem está começando! Leia o [CONTRIBUTING.md](CONTRIBUTING.md) e o [Código de Conduta](CODE_OF_CONDUCT.md). Antes de abrir um pull request, rode `./demo.sh testar`.

## Licença

[MIT](LICENSE). A AgIsoStack++ também é MIT, © The Open-Agriculture Developers.

## Créditos

Este projeto é feito sobre código aberto e normas públicas. O [CREDITOS.md](CREDITOS.md) diz, arquivo por arquivo, de onde veio cada parte e qual é a licença. Os principais:

- [Open-Agriculture / AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus) (MIT): a pilha ISOBUS que faz o trabalho pesado. O trator, o Task Controller e a plantadeira foram feitos a partir dos exemplos dela (`nmea2000_generator`, `task_controller_server` e `seeder_example`).
- [flutter_scene](https://pub.dev/packages/flutter_scene) (MIT): o 3D do simulador.
- [Low Poly Tractor](https://rubikfish.itch.io/low-poly-tractor), de rubikfish (CC0, domínio público): o modelo do trator.
- A plantadeira 3D é gerada por um script deste repositório (`ferramentas/gerar_plantadeira.py`).
- GDG / DevFest Cerrado Nortão.
