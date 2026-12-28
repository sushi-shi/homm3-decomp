@echo off
rem Runs the Visual Studio input generators with any Python 3 it
rem finds. The error lines have the form that shows them in the Error List.
setlocal
set "script=%~dp0retail_inputs.py"
set args=%*
if "%~1"=="--era" (
    set "script=%~dp0..\era\schema.py"
    set args="%~2"
)
set test=-c "import sys; sys.exit(sys.version_info < (3, 8))"
for %%P in ("py -3" python python3) do (
    %%~P %test% >nul 2>nul && (
        %%~P -B "%script%" %args%
        goto end
    )
)
rem Visual Studio's own Python is not on the PATH.
for /d %%D in ("%ProgramFiles(x86)%\Microsoft Visual Studio\Shared\Python3*_64") do (
    "%%~D\python.exe" %test% >nul 2>nul && (
        "%%~D\python.exe" -B "%script%" %args%
        goto end
    )
)
echo Heroes3.sln : error HOMM3: Python 3 was not found. It generates build inputs. Install it from https://www.python.org/downloads/windows/ and build again.
exit /b 1

:end
if errorlevel 1 (
    echo Heroes3.sln : error HOMM3: "%script%" could not generate build inputs. Its message is in the Output window.
    exit /b 1
)
