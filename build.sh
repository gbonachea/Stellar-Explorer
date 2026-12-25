#!/bin/bash
# Script para compilar StellarExplorer (C++/Qt6) en Linux

set -e

APP="StellarExplorer"
BUILD_DIR="build"

# --- Localizar Qt (preferentemente /opt/qt/<versión>/gcc_64) ---
QT_DIR="${QT_DIR:-$(ls -d /opt/qt/*/gcc_64 2>/dev/null | sort -V | tail -1)}"
QMAKE="${QT_DIR:+$QT_DIR/bin/qmake}"
if [ -z "$QMAKE" ]; then QMAKE="$(command -v qmake6 || true)"; fi
if [ ! -x "$QMAKE" ]; then
    echo "❌ Instala Qt 6.10 o posterior con Qt Quick, o define QT_DIR."
    exit 1
fi
export QT_DIR
QT_LIB_DIR="$("$QMAKE" -query QT_INSTALL_LIBS)"
export LD_LIBRARY_PATH="$QT_LIB_DIR:${LD_LIBRARY_PATH}"

echo "🔧 Usando Qt: $("$QMAKE" -query QT_VERSION)"

echo "🔍 Verificando dependencias del sistema..."
for dep in cmake g++ make; do
    if command -v "$dep" &>/dev/null; then
        echo "✅ $dep ya está instalado"
    else
        echo "📦 Instalando $dep..."
        if command -v apt &>/dev/null; then
            sudo apt install -y "$dep"
        else
            echo "❌ Falta $dep. Instálalo manualmente."
            exit 1
        fi
    fi
done

# Crear directorio de build
mkdir -p "$BUILD_DIR"

cd "$BUILD_DIR"

echo "⚙️  Configurando con CMake..."
cmake .. -DCMAKE_BUILD_TYPE=Release -DQt6_DIR="$QT_LIB_DIR/cmake/Qt6"

echo "🔨 Compilando..."
cmake --build . -- -j"$(nproc)"

cd ..

echo ""
echo "✅ Compilación exitosa."
echo "▶️  Para ejecutar:"
echo "    LD_LIBRARY_PATH=\"$QT_LIB_DIR\" ./$BUILD_DIR/$APP"

# Regenerar portable automáticamente
if [ -f "make-portable.sh" ]; then
    echo ""
    echo "📦 Regenerando versión portable..."
    bash make-portable.sh
fi
