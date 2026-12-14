. .\flags.ps1
& $cc @flags -c Checks.cpp -o check.obj
if($LASTEXITCODE){throw "Compile checks failed"}
& $lld -flavor link /subsystem:console /entry:StartChecks /nodefaultlib /opt:ref /out:Checks.exe check.obj objGuide.lib drawtest.obj @linkInputs
if($LASTEXITCODE){throw "Link checks failed"}
Copy-Item release\Plugins\Walker\Walker.dll . -Force
.\Checks.exe "--folder=$root\Plugins\AltRadar"
if($LASTEXITCODE){throw "Checks failed $LASTEXITCODE"}
