@echo off
setlocal
set "git_date="
for /f %%i in ('git log -1 "--pretty=%%cd" "--date=format:%%Y.%%m.%%d_%%H.%%M"') do set "git_date=%%i"
if not defined git_date exit /b 1

set "image=%~1"
set "output=%image%_%git_date%.bin"
copy /y /b "%image%.binary" "%output%" >NUL || exit /b 1
echo File %output% created
