# package.ps1 - builds the release folder dist/TheGodExperiment and dist/TheGodExperiment.zip
# (FINISH_PLAN.md Phase 5.2). Run from the repo root in PowerShell:  .\tools\package.ps1
# It rebuilds Release x64, copies the exe + data/ + credits + licences, adds Demo.bat (starts the demo
# world on day 165, see FINISH_PLAN.md section 10) and zips the folder. Nothing in the repo is changed
# except dist/, which git ignores.
$ErrorActionPreference = 'Stop'
$cmake = 'C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'
if (-not (Test-Path $cmake)) { $cmake = 'cmake' }

& $cmake --build build --config Release -- -m
if ($LASTEXITCODE -ne 0) { throw 'Release build failed' }

$out = 'dist\TheGodExperiment'
if (Test-Path 'dist') { Remove-Item -Recurse -Force 'dist' }
New-Item -ItemType Directory -Force "$out\licenses" | Out-Null

Copy-Item 'build\gui\Release\TheGodExperiment.exe' $out
Copy-Item -Recurse 'data' "$out\data"
Copy-Item 'CREDITS.md' $out
Copy-Item 'third_party\FastNoiseLite\LICENSE' "$out\licenses\FastNoiseLite-LICENSE.txt"
Copy-Item 'third_party\FluentUI-Icons-LICENSE.txt' "$out\licenses\FluentUI-Icons-LICENSE.txt"
# nlohmann/json keeps its MIT notice in the header itself; ship that notice as a text file.
@'
MIT License

Copyright (c) 2013-2023 Niels Lohmann <https://nlohmann.me>

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and
associated documentation files (the "Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the
following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial
portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT
LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO
EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.
'@ | Set-Content -Encoding ascii "$out\licenses\nlohmann-json-LICENSE.txt"

@'
@echo off
rem Demo world: seed 55, already run to day 165 (first theft day 124, 3-step cause chain on day 173).
start "" "%~dp0TheGodExperiment.exe" --legacy --seed 55 --days 165
'@ | Set-Content -Encoding ascii "$out\Demo.bat"

@'
The God Experiment (C++20 + MFC, Windows 10/11 x64)

  TheGodExperiment.exe   new world, seed 55, day 0
  Demo.bat               the demo world, already on day 165

No installer and no extra DLLs: MFC and the C runtime are linked in. Keep the data folder next to the exe.
Keys: F1 quick guide, Space run/pause, 1-9 and 0 Lens tabs, F find a person, P pick two map tiles for the path race,
      Alt+Left / Alt+Right back / forward, C show/hide pseudocode, Esc clear selection.
Menus: File (new / load / save; also the Save and Load buttons), View (run / step / speed),
       God Mode (start a fire, add food, edit a person). God Mode changes apply when the next day runs.
'@ | Set-Content -Encoding ascii "$out\README.txt"

Compress-Archive -Path $out -DestinationPath 'dist\TheGodExperiment.zip' -Force
Get-ChildItem -Recurse $out | Select-Object FullName, Length | Format-Table -AutoSize
"zip: {0:N0} bytes" -f (Get-Item 'dist\TheGodExperiment.zip').Length
