#!/bin/bash

# demo 디렉터리에서 실행한다. uname 구현에 따라
# 사용할 수 있는 옵션이 달라 두 가지를 시도한다.
OS_NAME=`uname -o 2>/dev/null || uname -s`

# 운영체제마다 다른 OpenGL 라이브러리 이름과 링크 방식을 선택한다.
if [ $OS_NAME == "Msys" ]; then
    GLFLAG="-lopengl32"
elif [ $OS_NAME == "Darwin" ]; then
    GLFLAG="-framework OpenGL"
else
    GLFLAG="-lGL"
fi

# 헤더 경로와 C11 컴파일 옵션에 SDL2, OpenGL,
# 수학 라이브러리를 연결하는 옵션을 더한다.
CFLAGS="-I../src -Wall -std=c11 -pedantic `sdl2-config --libs` $GLFLAG -lm -O3 -g"

# 데모 코드와 렌더러, microui 본체를 함께 컴파일해 실행 파일 하나를 만든다.
gcc main.c renderer.c ../src/microui.c $CFLAGS

