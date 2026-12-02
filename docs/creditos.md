# Créditos e origem de cada parte

Este projeto foi construído **sobre projetos de código aberto e normas públicas**. Esta página diz, arquivo por arquivo, de onde veio cada parte, qual é a licença e o que foi mudado. O mesmo texto está no [CREDITOS.md](https://github.com/jmfdev6/isobus_flutter/blob/main/CREDITOS.md) da raiz do repositório.

Cada arquivo de código também traz no cabeçalho uma linha `BASE:` (o projeto do qual foi feito) ou `REFERÊNCIA:` (o que foi consultado).

## Projetos de código aberto usados

| Projeto | Licença | Como é usado |
|---|---|---|
| [AgIsoStack++](https://github.com/Open-Agriculture/AgIsoStack-plus-plus), Open-Agriculture | MIT | A pilha ISOBUS inteira (CAN, J1939, ISO 11783, NMEA 2000). Submódulo em `third_party/`, sem modificação. Os exemplos dela são a base do trator, do TC e da plantadeira. |
| [flutter_scene](https://pub.dev/packages/flutter_scene), Brandon DeRosier | MIT | O motor 3D do simulador (importa `.glb`, materiais PBR, sombras). |
| [Flutter](https://flutter.dev) e [Dart](https://dart.dev), Google | BSD-3 | Os apps e a ponte FFI. |
| [package:ffi](https://pub.dev/packages/ffi), Dart project authors | BSD-3 | `Utf8`, `calloc` na ponte Dart ↔ C. |
| [vector_math](https://pub.dev/packages/vector_math), The Flutter Authors | BSD-3 | Vetores e quaternions da cena. |
| [Low Poly Tractor](https://rubikfish.itch.io/low-poly-tractor), rubikfish | **CC0 1.0** (domínio público) | O modelo 3D do trator. |
| [MkDocs](https://www.mkdocs.org) e [Material for MkDocs](https://squidfunk.github.io/mkdocs-material/) | BSD-2 / MIT | O site da documentação. |

## Arquivo por arquivo

### C++ (`nativo/`)

| Arquivo | Origem | O que é nosso |
|---|---|---|
| `nativo/trator/trator.cpp` | **Feito a partir de** `examples/nmea2000/nmea2000_generator/main.cpp` da AgIsoStack++ (MIT) | O percurso de ida e volta no talhão e a mensagem de velocidade de solo (PGN 0xFE49). |
| `nativo/ponte/tc.cpp` | **Feito a partir de** `examples/task_controller_server/main.cpp` da AgIsoStack++ (MIT): a classe `MyTCServer`, com os mesmos métodos na mesma ordem | Guardar e ler o DDOP, assinar os valores e repassá-los ao Dart. |
| `nativo/plantadeira/section_control_implement_sim.cpp` | **Cópia modificada** de `examples/seeder_example/section_control_implement_sim.cpp` da AgIsoStack++ (MIT) | As linhas marcadas com `[cabine]`: consumo de semente e switches no automático. |
| A plantadeira (`build/seeder`) | **O `seeder_example` da AgIsoStack++, sem modificação** (exceto o arquivo acima) | Nada: o CMake compila os arquivos direto do submódulo. |
| `nativo/ponte/vt.cpp` | Implementa a classe abstrata `VirtualTerminalServer` da AgIsoStack++ (MIT). Referência de comportamento: [AgIsoVirtualTerminal](https://github.com/Open-Agriculture/AgIsoVirtualTerminal) (GPL-3.0), **consultado, nenhum código copiado** | Transformar o object pool numa lista de desenho para o Flutter. |
| `nativo/ponte/agiso.cpp`, `agiso.h` | API da AgIsoStack++ usada como nos exemplos `nmea2000_parser`, `nmea2000_generator` e `common/create_can_driver` | A cola entre a pilha e o Dart (funções C, eventos). |

### Dart e Flutter

| Arquivo | Base ou referência |
|---|---|
| `pacotes/agiso/lib/agiso.dart` | Documentação oficial do [dart:ffi](https://dart.dev/interop/c-interop): `lookupFunction`, `NativeCallable.listener`. |
| `pacotes/agiso/lib/geo.dart` | Ponto dentro de polígono por par-ou-ímpar: [PNPOLY, W. Randolph Franklin](https://wrfranklin.org/Research/Short_Notes/pnpoly.html). TC-GEO e TC-SEC: [funcionalidades ISOBUS da AEF](https://www.aef-online.org/the-aef/isobus-functionalities.html). |
| `apps/simulador/lib/fisica.dart` | Modelo cinemático de bicicleta, como em [PythonRobotics](https://github.com/AtsushiSakai/PythonRobotics) (MIT) e em R. Rajamani, *Vehicle Dynamics and Control*, cap. 2. |
| `pacotes/cena/lib/cena.dart`, `talhao.dart` | API do [flutter_scene](https://pub.dev/packages/flutter_scene) (MIT). Chão com [value noise](https://en.wikipedia.org/wiki/Value_noise). |
| `apps/cabine/lib/tela_vt.dart` | `CustomPainter` do Flutter, desenhando os objetos da ISO 11783-6 que o `vt.cpp` entrega. |

### Modelos 3D (`pacotes/cena/assets/`)

| Arquivo | Origem |
|---|---|
| `tractor.glb` | [Low Poly Tractor](https://rubikfish.itch.io/low-poly-tractor) de **rubikfish**, **CC0 1.0**. O original está intacto em `ferramentas/originais/tractor_scaled.glb`. O `ferramentas/preparar_trator.py` só gira, põe em escala, cria pivôs nas rodas e pinta de vermelho; nenhum vértice é alterado. O modelo não tem textura: não há logo nem marca. |
| `plantadeira.glb` | **Gerado** pelo `ferramentas/gerar_plantadeira.py` deste repositório, a partir de caixas e cilindros. Nenhum arquivo de terceiros. |

Para refazer os dois:

```bash
python3 ferramentas/preparar_trator.py
python3 ferramentas/gerar_plantadeira.py
```

O formato `.glb` segue a especificação aberta [glTF 2.0](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html) do Khronos Group.

## Normas e documentos públicos

O protocolo segue normas públicas. Nenhuma informação vem de documentos privados de empresas.

| Assunto | Fonte |
|---|---|
| ISOBUS (VT, TC, DDOP, velocidade de solo) | ISO 11783 partes 6, 7 e 10; a AgIsoStack++ as implementa |
| Dicionário de dados (DDIs 11, 78, 160, 161...) | [isobus.net, ISO 11783-11](https://www.isobus.net/isobus/dDEntity), público |
| Rotação do motor (EEC1, PGN 0xF004) | SAE J1939-71 |
| GPS (PGNs 129025, 129026, 129029, 127250) | NMEA 2000; os campos e resoluções são os das classes da AgIsoStack++ |
| Funcionalidades TC-GEO e TC-SEC | [AEF, ISOBUS functionalities](https://www.aef-online.org/the-aef/isobus-functionalities.html) |
| Rede CAN virtual no Linux | [SocketCAN, documentação do kernel](https://docs.kernel.org/networking/can.html) |

## Dados inventados para a demo

O talhão (60 × 120 m em Sinop, MT), as zonas de prescrição e as taxas (12 e 20 mil sementes/ha) são inventados para a palestra. Não vêm de nenhum cliente nem de nenhuma empresa.
