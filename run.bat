@echo off
chcp 65001 > nul
if not exist libfreeglut.dll (
    echo Copying libfreeglut.dll to current directory...
    copy "Vendor\FreeGLUT\freeglut\bin\libfreeglut.dll" . > nul
)

taskkill /F /IM project_win.exe >nul 2>&1

echo Compiling project_win.c, AI.c, and connection.c...
gcc project_win.c AI.c connection.c -o project_win.exe -I"Vendor\FreeGLUT\freeglut\include" -L"Vendor\FreeGLUT\freeglut\lib" -lfreeglut -lopengl32 -lglu32 -lws2_32
if %errorlevel% neq 0 (
    echo.
    echo Compilation failed!
    pause
    exit /b %errorlevel%
)
echo Compilation successful! Starting game...
start project_win.exe
