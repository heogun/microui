#!/bin/bash
set -eu
cd "$(dirname "$0")"

# uname 구현에 따라 사용할 수 있는 옵션이 달라 두 가지를 시도한다.
OS_NAME=`uname -o 2>/dev/null || uname -s`

# 운영체제마다 다른 OpenGL 라이브러리 이름과 링크 방식을 선택한다.
if [ $OS_NAME == "Msys" ]; then
    GLFLAG="-lopengl32"
elif [ $OS_NAME == "Darwin" ]; then
    GLFLAG="-framework OpenGL"
else
    GLFLAG="-lGL"
fi

# SDL과 글꼴 라이브러리는 데모에만 연결한다. microui 본체는 C만으로 빌드된다.
flags=(-I../src -Wall -Wextra -std=c11 -pedantic -O3 -g)
if [ "${1:-}" = test ]; then
    gcc "${flags[@]}" ../tests/utf8.c ../src/microui.c -lm -o test-utf8
    ./test-utf8
    source_file=../tests/ime.c
    binary=test-ime
else
    source_file=main.c
    binary=a.out
fi
pkg-config --print-errors --exists sdl2 SDL2_ttf
gcc "${flags[@]}" "$source_file" renderer.c ../src/microui.c \
    $(pkg-config --cflags --libs sdl2 SDL2_ttf) $GLFLAG -lm -o "$binary"
if [ "$binary" = test-ime ]; then
    ./test-ime
fi

