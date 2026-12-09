#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SKETCH_DIR="$SCRIPT_DIR/watchdog_cadena_frio"
CLI="/home/jr_g/.local/bin/arduino-cli"
CONFIG="/home/jr_g/.arduino15/arduino-cli.yaml"
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=huge_app,PSRAM=opi"
BUILD_DIR="$SCRIPT_DIR/build"
BIN_FILE="$BUILD_DIR/watchdog_cadena_frio.ino.bin"

REBUILD=0
PORT=""

for arg in "$@"; do
  case "$arg" in
    --rebuild|-r)
      REBUILD=1
      ;;
    /dev/*)
      PORT="$arg"
      ;;
    *)
      echo "Uso: $0 [--rebuild] [/dev/ttyACM0]"
      exit 1
      ;;
  esac
done

if [[ "$REBUILD" -eq 1 || ! -f "$BIN_FILE" ]]; then
  echo "==> Compilando firmware offline ($FQBN)..."
  "$CLI" --config-file "$CONFIG" compile \
    --fqbn "$FQBN" \
    --build-property "runtime.tools.ctags.path=/home/jr_g/.arduino15/packages/builtin/tools/ctags/5.8-arduino11" \
    --output-dir "$BUILD_DIR" \
    "$SKETCH_DIR"
else
  echo "==> Usando binario precompilado en $BUILD_DIR (pasa --rebuild para recompilar)..."
fi

if [[ -z "$PORT" ]]; then
  # Prefer Espressif USB VID (303a) so an Arduino Mega (2341) used as 5V PSU is never chosen.
  for dev in /dev/ttyACM* /dev/ttyUSB*; do
    [[ -e "$dev" ]] || continue
    vid_file="/sys/class/tty/$(basename "$dev")/device/../idVendor"
    if [[ -r "$vid_file" ]] && [[ "$(cat "$vid_file" 2>/dev/null)" == "303a" ]]; then
      PORT="$dev"
      break
    fi
  done
fi

if [[ -z "$PORT" ]]; then
  for dev in /dev/ttyACM* /dev/ttyUSB*; do
    [[ -e "$dev" ]] || continue
    vid_file="/sys/class/tty/$(basename "$dev")/device/../idVendor"
    if [[ -r "$vid_file" ]] && [[ "$(cat "$vid_file" 2>/dev/null)" == "2341" ]]; then
      echo "Aviso: ignorando Arduino en $dev (VID 2341, solo fuente 5V)."
      continue
    fi
    PORT="$dev"
    break
  done
fi

if [[ -z "$PORT" ]]; then
  echo ""
  echo "Binario listo: $BIN_FILE"
  echo "No se detecto ningun puerto /dev/ttyACM* o /dev/ttyUSB*."
  echo "Conecta el ESP32-S3 por USB-C y ejecuta:"
  echo "  $0"
  exit 0
fi

if [[ ! -r "$PORT" || ! -w "$PORT" ]]; then
  echo ""
  echo "Permiso denegado sobre $PORT."
  echo "Ejecuta esto una vez en el lab y reintenta:"
  echo "  sudo chmod 666 $PORT"
  echo "O para permiso permanente (requiere re-login):"
  echo "  sudo usermod -aG dialout \$USER"
  exit 1
fi

echo "==> Flasheando ESP32-S3 en $PORT..."
"$CLI" --config-file "$CONFIG" upload \
  --fqbn "$FQBN" \
  --port "$PORT" \
  --input-dir "$BUILD_DIR"

echo ""
echo "==> Flasheo OK. Abriendo monitor serie 115200 baud (Ctrl+] para salir en miniterm)..."
if python3 -c "import serial" >/dev/null 2>&1; then
  exec python3 -m serial.tools.miniterm "$PORT" 115200
else
  exec "$CLI" --config-file "$CONFIG" monitor --port "$PORT" --config baudrate=115200
fi
