@echo off
rem Builds UGVR.dll v4 (attach model + room-scale; MSVC x64 from D:\VSBuildTools) plus selftest.exe, selftest_v2.exe, selftest_v4.exe (maths only, no engine code).
rem Output stays in this folder. Never copy anything into the game folder from here.
call "D:\VSBuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
if not defined SDK set SDK=%USERPROFILE%\github-backups\staging\unreal-gold\dl-sdk-227k_15\sdk
set DEFS=/DWIN32=1 /DWIN64=1 /D_WINDOWS /DUNICODE=1 /D_UNICODE=1 /D_CRT_SECURE_NO_WARNINGS=1 /DNDEBUG /D_RELEASE /DRELEASE /DUTGLR_UNREAL_227_BUILD /DUGVR_API=__declspec(dllexport)
cl /nologo /c /O2 /MD /EHsc /std:c++17 /W3 /Zc:wchar_t %DEFS% /I"%SDK%\Core\Inc" /I"%SDK%\Engine\Inc" "%~dp0UGVR.cpp" /Fo"%~dp0UGVR.obj" || exit /b 1
link /nologo /DLL /MAP:"%~dp0UGVR.map" /OUT:"%~dp0UGVR.dll" "%~dp0UGVR.obj" "%SDK%\Core\Lib\x64\Core.lib" "%SDK%\Engine\Lib\x64\Engine.lib" user32.lib kernel32.lib || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /W3 "%~dp0selftest.cpp" /Fo"%~dp0selftest.obj" /Fe"%~dp0selftest.exe" || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /W3 "%~dp0selftest_v2.cpp" /Fo"%~dp0selftest_v2.obj" /Fe"%~dp0selftest_v2.exe" || exit /b 1
cl /nologo /O2 /EHsc /std:c++17 /W3 "%~dp0selftest_v4.cpp" /Fo"%~dp0selftest_v4.obj" /Fe"%~dp0selftest_v4.exe" || exit /b 1
del /q "%~dp0*.obj" "%~dp0UGVR.exp" "%~dp0UGVR.lib" 2>nul
echo BUILD-OK
