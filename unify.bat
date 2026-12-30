@echo off
set ctime=%time: =0%
set ctime=%ctime::=;%
set ctime=%ctime:,=.%
set "out_source_name=out/source_%ctime%.cpp"
if not exist out ( mkdir out )
quom main.cpp "%out_source_name%"

if exist out\source.cpp (
    del out\source.cpp
)
cp %out_source_name% out\source.cpp