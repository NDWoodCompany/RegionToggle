@echo off
setlocal

windres RegionToggle.rc -O coff -o RegionToggle.res.o || exit /b 1
g++ -std=c++17 -O2 -s -mwindows -static -static-libgcc -static-libstdc++ ^
    RegionToggle.cpp RegionToggle.res.o ^
    -o RegionToggle.exe ^
    -lgdiplus -lole32 -ladvapi32 -luser32 -lgdi32 || exit /b 1

set "UPX_TOOL=upx.exe"
if not exist "%UPX_TOOL%" set "UPX_TOOL=..\upx.exe"
if not exist "%UPX_TOOL%" (
    echo upx.exe not found. Put upx.exe in this folder or the parent folder.
    exit /b 1
)

"%UPX_TOOL%" --best --lzma RegionToggle.exe || exit /b 1
"%UPX_TOOL%" -t RegionToggle.exe || exit /b 1

endlocal
