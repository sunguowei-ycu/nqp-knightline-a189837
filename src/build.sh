#!/usr/bin/env bash
# build.sh — 编译全部可执行文件
# 目标：产物要能在别的机器（CPU 服务器）上直接运行，所以：
#   1) 指令集用 x86-64-v2（2009 年后 CPU 通用，也是主流发行版二进制的最低要求），
#      不用 -march=native —— 那会把二进制绑死在本机 CPU 上；
#   2) 同时产出 -static 版本，静态链接后不依赖目标机的 glibc 版本。
# 若要在本机榨性能：NATIVE=1 ./build.sh，但那份产物不要拷给别人。
set -e
cd "$(dirname "$0")"
CXX=${CXX:-g++}
BASE="-O3 -std=c++17 -pthread"
if [ "${NATIVE:-0}" = "1" ]; then ARCH="-march=native"; else ARCH="-march=x86-64-v2"; fi

$CXX $BASE $ARCH -o qk qk.cpp
echo "  -> qk            （动态链接，$ARCH）"
$CXX $BASE $ARCH -static -o qk_static qk.cpp
echo "  -> qk_static     （静态链接，可跨机器）"
$CXX $BASE $ARCH -o qk128 qk128.cpp
echo "  -> qk128         （__int128，n>=23）"
$CXX $BASE $ARCH -static -o qk128_static qk128.cpp
echo "  -> qk128_static  （静态链接，可跨机器）"
if [ -f brute_gen.cpp ]; then
  $CXX -O3 -std=c++17 -o brute_gen brute_gen.cpp
  echo "  -> brute_gen     （全排列暴力校验，n<=10）"
fi
echo
echo "跨机器：把 qk_static 与 qk128_static 一起拷过去即可"
