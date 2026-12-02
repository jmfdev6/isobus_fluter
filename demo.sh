#!/usr/bin/env bash
# demo.sh — a demo inteira com um comando
#
#   ./demo.sh instalar            primeira vez: instala os programas (pede a senha) e compila tudo
#   ./demo.sh iniciar [opções]    sobe a rede CAN, a cabine, a plantadeira e o simulador
#   ./demo.sh preparar            só recompila (o instalar já faz isso)
#   ./demo.sh parar               desliga tudo
#   ./demo.sh status              o que está rodando
#   ./demo.sh testar              as verificações e os testes com a rede CAN
#   ./demo.sh rede                abre um shell na rede da demo (para o candump, por exemplo)
#
# Opções do iniciar:
#   --automatico      sem motorista: o ./build/trator anda sozinho e o simulador só assiste
#   o resto vai para o simulador
#
# A rede: usa a vcan0 se ela existir; senão cria uma "bolha" só desta demo (sem senha,
# veja scripts/bolha.sh); se o sistema não deixar, cria a vcan0 pedindo a senha.
set -euo pipefail
cd "$(dirname "$0")"
RAIZ=$PWD
DEMO=$RAIZ/.demo
CABINE=$RAIZ/apps/cabine/build/linux/x64/release/bundle/cabine
SIMULADOR=$RAIZ/apps/simulador/build/linux/x64/release/bundle/simulador

azul() { printf '\033[1;34m%s\033[0m\n' "$*"; }
erro() {
  printf '\033[1;31merro:\033[0m %s\n' "$*" >&2
  exit 1
}

# o mise: no PATH, ou recém-instalado em ~/.local/bin (antes de abrir outro terminal)
MISE=$(command -v mise 2>/dev/null || true)
[[ -z "$MISE" && -x "$HOME/.local/bin/mise" ]] && MISE=$HOME/.local/bin/mise

# o Flutter do mise.toml (3.47.9), se o mise estiver instalado; senão, o do PATH
flutter_() {
  if [[ -n "$MISE" ]]; then "$MISE" exec -- flutter "$@"; else flutter "$@"; fi
}
dart_() {
  if [[ -n "$MISE" ]]; then "$MISE" exec -- dart "$@"; else dart "$@"; fi
}

# GNOME novo (Ubuntu 25.04+) tirou a chave "antialiasing" que o GTK3 lê no Wayland, e
# os apps Flutter fecham ao abrir. Pelo XWayland (GDK_BACKEND=x11) eles funcionam.
if [[ -n "${WAYLAND_DISPLAY:-}" && -z "${GDK_BACKEND:-}" ]] &&
  gsettings list-keys org.gnome.settings-daemon.plugins.xsettings >/dev/null 2>&1 &&
  ! gsettings list-keys org.gnome.settings-daemon.plugins.xsettings | grep -qx antialiasing; then
  export GDK_BACKEND=x11
fi

PACOTES="git curl build-essential cmake ninja-build pkg-config libgtk-3-dev can-utils"

# Primeira vez: os programas do sistema, o mise (que baixa o Flutter certo) e a compilação
instalar() {
  [[ "$(uname)" == Linux ]] || erro "a demo precisa de Linux (SocketCAN)"
  if command -v apt-get >/dev/null; then
    azul "programas do sistema (vai pedir a sua senha; ao digitar, nada aparece)..."
    sudo apt-get update
    # shellcheck disable=SC2086
    sudo apt-get install -y $PACOTES
  else
    azul "sem apt: instale você mesmo o equivalente a: $PACOTES"
  fi
  if [[ -z "$MISE" ]] && ! command -v flutter >/dev/null; then
    azul "mise (ele baixa o Flutter 3.47.9 só para este projeto)..."
    curl -fsSL https://mise.run | sh
    MISE=$HOME/.local/bin/mise
    grep -q 'mise activate' "$HOME/.bashrc" 2>/dev/null ||
      echo 'eval "$(~/.local/bin/mise activate bash)"' >>"$HOME/.bashrc"
  fi
  preparar
}

preparar() {
  [[ "$(uname)" == Linux ]] || erro "a demo precisa de Linux (SocketCAN)"
  for c in cmake git pkg-config; do
    command -v "$c" >/dev/null || erro "falta o $c: rode ./demo.sh instalar"
  done
  command -v flutter >/dev/null || [[ -n "$MISE" ]] ||
    erro "falta o Flutter: rode ./demo.sh instalar"
  if [[ -n "$MISE" ]]; then
    # o mise.toml fixa o Flutter 3.47.9: confia neste projeto e baixa a versão, se faltar
    "$MISE" trust --quiet "$RAIZ/mise.toml" >/dev/null 2>&1 || true
    azul "Flutter do mise.toml (na primeira vez, baixa ~1 GB)..."
    "$MISE" install
  fi
  if [[ ! -f third_party/AgIsoStack-plus-plus/CMakeLists.txt ]]; then
    azul "baixando a AgIsoStack++ (submódulo)..."
    git submodule update --init --recursive
  fi
  azul "compilando a ponte, o trator e a plantadeira (C++)..."
  local gerador=()
  command -v ninja >/dev/null && gerador=(-G Ninja)
  [[ -f build/CMakeCache.txt ]] || cmake -S . -B build "${gerador[@]}" -DCMAKE_BUILD_TYPE=Release
  cmake --build build
  azul "pacote Dart..."
  (cd pacotes/agiso && dart_ pub get >/dev/null)
  for app in cabine simulador; do
    azul "compilando o app $app (Flutter)..."
    (cd "apps/$app" && flutter_ pub get >/dev/null && flutter_ build linux --release)
  done
  azul "pronto. Agora: ./demo.sh iniciar"
}

# Ao terminar, diz como continuar (o PATH só enxerga o mise num terminal novo)
dica_terminal_novo() {
  command -v mise >/dev/null || [[ -z "$MISE" ]] ||
    echo "  (os comandos flutter e mise valem nos próximos terminais; o ./demo.sh já funciona neste)"
}

# A rede da demo: a vcan0 deste computador, ou a bolha (sem sudo)
PREFIXO=()
abrir_rede() {
  if ip link show vcan0 >/dev/null 2>&1; then
    PREFIXO=()
    echo "vcan0" >"$DEMO/rede"
  elif ./scripts/bolha.sh criar >/dev/null 2>&1; then
    PREFIXO=("$RAIZ/scripts/bolha.sh" entrar)
    echo "bolha" >"$DEMO/rede"
  else
    # Ubuntu 24.04+ bloqueia a bolha sem senha: cria a vcan0 de verdade, com sudo
    azul "este Linux não deixa criar a rede sem senha: criando a vcan0 (pede a sua senha)..."
    ./scripts/setup_vcan.sh >/dev/null || erro "não deu para criar a rede CAN (veja 'Se der errado' no README)"
    PREFIXO=()
    echo "vcan0" >"$DEMO/rede"
  fi
}

# sobe um programa na rede da demo, guarda o pid e o registro
rodar() { # $1 = nome, $2 = pasta, o resto = o comando
  local nome=$1 pasta=$2
  shift 2
  (cd "$pasta" && exec "${PREFIXO[@]}" "$@" >"$DEMO/$nome.log" 2>&1 </dev/null) &
  echo $! >"$DEMO/$nome.pid"
}

esperar() { # $1 = arquivo, $2 = padrão, $3 = segundos
  for ((i = 0; i < $3 * 2; i++)); do
    grep -q "$2" "$1" 2>/dev/null && return 0
    sleep 0.5
  done
  return 1
}

rodando() { [[ -f "$DEMO/$1.pid" ]] && kill -0 "$(cat "$DEMO/$1.pid")" 2>/dev/null; }

iniciar() {
  local automatico=0 resto=()
  while [[ $# -gt 0 ]]; do
    case $1 in
      --automatico) automatico=1 ;;
      *) resto+=("$1") ;;
    esac
    shift
  done
  [[ -x "$CABINE" && -x "$SIMULADOR" && -x build/seeder ]] || preparar
  parar >/dev/null 2>&1 || true
  mkdir -p "$DEMO"
  abrir_rede
  azul "rede: $(cat "$DEMO/rede")"

  # a ordem importa: a cabine antes da plantadeira (ela guarda o que mostrou na tela)
  azul "cabine..."
  rodar cabine "$RAIZ" "$CABINE"
  sleep 4
  azul "plantadeira..."
  rodar plantadeira "$RAIZ/build" ./seeder --interface vcan0
  esperar "$DEMO/cabine.log" "assinei" 60 || erro "a plantadeira não conectou ao TC: veja $DEMO/cabine.log"
  if ((automatico)); then
    azul "trator automático e simulador (só assistindo)..."
    rodar trator "$RAIZ" ./build/trator --interface vcan0 --kmh 8
    rodar simulador "$RAIZ" "$SIMULADOR" --ouvinte
  else
    azul "simulador (você dirige)..."
    rodar simulador "$RAIZ" "$SIMULADOR" "${resto[@]}"
  fi
  cat <<EOF

  A demo está no ar. No simulador: W acelera, A/D volante,
  C câmera. Registros em .demo/   Para desligar: ./demo.sh parar
EOF
}

parar() {
  [[ -d "$DEMO" ]] || return 0
  for p in "$DEMO"/*.pid; do
    [[ -f "$p" ]] || continue
    kill "$(cat "$p")" 2>/dev/null || true
    rm -f "$p"
  done
  if [[ "$(cat "$DEMO/rede" 2>/dev/null)" == bolha ]]; then
    ./scripts/bolha.sh destruir >/dev/null 2>&1 || true
  fi
  rm -f "$DEMO/rede"
  echo "demo desligada"
}

status() {
  echo "rede: $(cat "$DEMO/rede" 2>/dev/null || echo 'nenhuma')"
  for nome in cabine plantadeira simulador trator; do
    if rodando "$nome"; then echo "  $nome: rodando"; elif [[ -f "$DEMO/$nome.log" ]]; then echo "  $nome: parado"; fi
  done
}

testar() {
  for nome in cabine plantadeira simulador trator; do
    rodando "$nome" && erro "a demo está rodando: ./demo.sh parar antes de testar"
  done
  [[ -x build/seeder && -x build/trator ]] || preparar
  azul "pacote Dart: análise..."
  (cd pacotes/agiso && dart_ analyze)
  azul "simulador: física..."
  (cd apps/simulador && dart_ --enable-asserts lib/fisica.dart)
  # os testes com a rede CAN numa bolha só deles, sem mexer na vcan0 nem na da demo
  azul "Task Controller com a plantadeira..."
  XDG_RUNTIME_DIR=$(mktemp -d) ./scripts/teste_tc.sh
  azul "TC-GEO e TC-SEC com o trator..."
  XDG_RUNTIME_DIR=$(mktemp -d) ./scripts/teste_geo.sh
  azul "tudo certo"
}

rede() {
  if [[ "$(cat "$DEMO/rede" 2>/dev/null)" == bolha ]]; then
    exec ./scripts/bolha.sh entrar
  elif ip link show vcan0 >/dev/null 2>&1; then
    echo "a vcan0 está neste computador: use candump vcan0 em qualquer terminal"
  else
    erro "a demo não está rodando (./demo.sh iniciar)"
  fi
}

case "${1:-}" in
  instalar)
    instalar
    dica_terminal_novo
    ;;
  preparar) preparar ;;
  iniciar)
    shift
    iniciar "$@"
    ;;
  parar) parar ;;
  status) status ;;
  testar)
    shift
    testar "$@"
    ;;
  rede) rede ;;
  *)
    sed -n '2,/^set -euo/p' "$0" | sed '$d' | sed 's/^# \{0,1\}//'
    exit 2
    ;;
esac
