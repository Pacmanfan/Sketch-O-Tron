#!/bin/bash
# mkw.sh <disassembly> <out> [fs leaf: worst|zero]
# run in a scratch directory that holds weights.py, the disassembly and the instrumented build under trace/build
if [ "$3" = "zero" ]; then AP=0; WR=0; RM=0; EX=0; OP=0; RD=0; SK=0; CL=0; UB=0; else AP=3120; WR=3152; RM=3072; EX=2608; OP=2672; RD=2144; SK=2240; CL=1728; UB=1664; fi
python3 weights.py "$1" trace/build/sot_unit_tests "$2" --root "sot::Application::runProcessing()" \
 --alias "sot::PosixFileSystem::appendFile()=$AP" --alias "sot::PosixFileSystem::writeFile()=$WR" --alias "sot::PosixFileSystem::remove()=$RM" --alias "sot::PosixFileSystem::exists()=$EX" \
 --alias "sot::PosixFileSystem::openRead()=$OP" --alias "sot::@anon@::FileReadStream::read()=$RD" --alias "sot::@anon@::FileReadStream::seek()=$SK" \
 --alias "sot::@anon@::FileReadStream::~FileReadStream()=$CL" --alias "sot::PosixFileSystem::usedBytes()=$UB" --alias "sot::PosixFileSystem::totalBytes()=$UB" \
 --alias "sot::MemFileSystem::appendFile()=$AP" --alias "sot::MemFileSystem::writeFile()=$WR" --alias "sot::MemFileSystem::remove()=$RM" --alias "sot::MemFileSystem::exists()=$EX" \
 --alias "sot::MemFileSystem::openRead()=$OP" --alias "sot::MemFileSystem::readFile()=$OP" --alias "sot::MemFileSystem::fileSize()=$EX" --alias "sot::MemFileSystem::rename()=$AP" \
 --alias "sot::StringReadStream::read()=$RD" --alias "sot::StringReadStream::seek()=$SK" --alias "sot::StringReadStream::~StringReadStream()=$CL" \

