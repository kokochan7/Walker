. .\flags.ps1
& $cc @flags -c Checks.cpp -o check.obj
if($LASTEXITCODE){throw "Compile checks failed"}
& $lld -flavor link /subsystem:console /entry:StartChecks /nodefaultlib /opt:ref /out:Checks.exe check.obj objGuide.lib drawtest.obj obj\imgui.obj obj\imgui_tables.obj obj\imgui_widgets.obj (Get-ChildItem obj\*.lib -Name|ForEach-Object {"obj\$_"})
if($LASTEXITCODE){throw "Link checks failed"}
Copy-Item release\Plugins\RadarGuide\RadarGuide.dll . -Force
.\Checks.exe "--folder=$root\Plugins\AltRadar"
if($LASTEXITCODE){throw "Checks failed $LASTEXITCODE"}
