. .\flags.ps1
& $cc @flags -c Checks.cpp -o check.obj
if($LASTEXITCODE){throw "Compile checks failed"}
& $lld -flavor link /subsystem:console /entry:StartChecks /nodefaultlib /opt:ref /out:Checks.exe check.obj objGuide.lib drawtest.obj @linkInputs
if($LASTEXITCODE){throw "Link checks failed"}
Copy-Item release\Plugins\Walker\Walker.dll . -Force
$scratch=Join-Path ([IO.Path]::GetTempPath()) ("WalkerTest-"+[guid]::NewGuid().ToString('N'))
$targets=Join-Path $scratch 'AltRadar\config\targets'
$plugin=Join-Path $scratch 'Walker'
New-Item -ItemType Directory -Path $plugin,$targets -Force|Out-Null
Copy-Item -LiteralPath "$root\Plugins\AltRadar\config\targets\endgame.json" -Destination $targets
.\Checks.exe "--folder=$plugin"
if($LASTEXITCODE){throw "Checks failed $LASTEXITCODE"}

& $cc @flags -c InputChecks.cpp -o inputchecks.obj
if($LASTEXITCODE){throw "Compile input checks failed"}
& $lld -flavor link /subsystem:console /entry:InputChecks /nodefaultlib /opt:ref /out:InputChecks.exe inputchecks.obj obj\imgui_draw.obj @linkInputs
if($LASTEXITCODE){throw "Link input checks failed"}
.\InputChecks.exe
if($LASTEXITCODE){throw "Input check failed $LASTEXITCODE"}
