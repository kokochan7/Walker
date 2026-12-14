param(
 [Parameter(Mandatory)][string]$ExampleRoot,
 [Parameter(Mandatory)][string]$LlvmDir,
 [string]$FixerRoot
)
$ErrorActionPreference='Stop'
$sdk=(Resolve-Path (Join-Path $ExampleRoot 'POEFixer\plugin_sdk')).Path
$inspector=(Resolve-Path (Join-Path $LlvmDir 'llvm-readobj.exe')).Path
$cc=(Resolve-Path (Join-Path $LlvmDir 'clang.exe')).Path
$lld=(Resolve-Path (Join-Path $LlvmDir 'lld.exe')).Path
if($FixerRoot){$root=(Resolve-Path $FixerRoot).Path}
Push-Location $PSScriptRoot
try{
    New-Item -ItemType Directory -Path obj,release\Plugins\Walker -Force|Out-Null
    . .\flags.ps1
    . .\imports.ps1
    Build-Imgui
    & $cc @flags -c Walker.cpp -o guide.obj
    if($LASTEXITCODE){throw 'Native code failed to compile'}
    & $lld -flavor link /dll /machine:x64 /nodefaultlib /entry:Entry /opt:ref /map:obj\Walker.map /out:release\Plugins\Walker\Walker.dll /implib:objGuide.lib guide.obj obj\imgui_draw.obj @linkInputs
    if($LASTEXITCODE){throw 'Native link failed'}
    & .\VerifyHeap.ps1 -Dll .\release\Plugins\Walker\Walker.dll -Inspector $inspector
    if($FixerRoot){
        $hostflags=$flags |Where-Object {$_ -ne '-DIMGUI_DISABLE_DEFAULT_FONT'}
        & $cc @hostflags -c "$img\imgui_draw.cpp" -o drawtest.obj
        if($LASTEXITCODE){throw 'Test host compilation failed'}
        . .\test.ps1
    }
}finally{Pop-Location}
