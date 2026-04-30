@echo off
if not exist libfreeglut.dll (
    echo Copying libfreeglut.dll to current directory...
    copy "Vendor\FreeGLUT\freeglut\bin\x64\libfreeglut.dll" . > nul
)

taskkill /F /IM project_win.exe >nul 2>&1

echo Compiling project_win.c and AI.c...
gcc project_win.c AI.c -o project_win.exe -I"Vendor\FreeGLUT\freeglut\include" -L"Vendor\FreeGLUT\freeglut\lib\x64" -lfreeglut -lopengl32 -lglu32
if %errorlevel% neq 0 (
    echo.
    echo Compilation failed!
    pause
    exit /b %errorlevel%
)
echo Compilation successful! Starting game...
start project_win.exe
