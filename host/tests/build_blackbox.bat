@echo off
chcp 65001 >nul
call "D:\VS 2026\VC\Auxiliary\Build\vcvars64.bat" >nul
cl /EHsc /std:c++17 /utf-8 /I "..\src" /I "C:\Users\MA\.nuget\packages\nlohmann.json\3.11.3\build\native\include" "blackbox_check.cpp" "..\src\service\Services.cpp" "..\src\storage\Store.cpp" /Fe:blackbox_check.exe /Fo:
