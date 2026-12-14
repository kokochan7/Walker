param(
 [Parameter(Mandatory)][string]$ExampleRoot,
 [Parameter(Mandatory)][string]$LlvmDir,
 [string]$FixerRoot
)
$ErrorActionPreference='Stop'
$sdk=(Resolve-Path (Join-Path $ExampleRoot 'POEFixer\plugin_sdk')).Path
$cc=(Resolve-Path (Join-Path $LlvmDir 'clang.exe')).Path
$lld=(Resolve-Path (Join-Path $LlvmDir 'lld.exe')).Path
if($FixerRoot){$root=(Resolve-Path $FixerRoot).Path}
Push-Location $PSScriptRoot
try{
    New-Item -ItemType Directory -Path obj,release\Plugins\RadarGuide -Force|Out-Null
    . .\flags.ps1
    . .\imports.ps1
    Build-Imgui
    & $cc @flags -c RadarGuide.cpp -o guide.obj
    if($LASTEXITCODE){throw 'Native code failed to compile'}
    & $lld -flavor link /dll /machine:x64 /nodefaultlib /entry:Entry /opt:ref /out:release\Plugins\RadarGuide\RadarGuide.dll /implib:objGuide.lib guide.obj (Get-ChildItem obj\*.obj,obj\*.lib -Name|ForEach-Object {"obj\$_"})
    if($LASTEXITCODE){throw 'Native link failed'}
    if($FixerRoot){
        $hostflags=$flags |Where-Object {$_ -ne '-DIMGUI_DISABLE_DEFAULT_FONT'}
        & $cc @hostflags -c "$img\imgui_draw.cpp" -o drawtest.obj
        if($LASTEXITCODE){throw 'Test host compilation failed'}
        . .\test.ps1
    }
}finally{Pop-Location}
