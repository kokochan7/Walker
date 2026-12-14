param([Parameter(Mandatory)][string]$Dll,[Parameter(Mandatory)][string]$Inspector)
$ErrorActionPreference='Stop'
$imports=& $Inspector --coff-imports $Dll
if($LASTEXITCODE -ne 0){throw 'Could not inspect the plugin import table'}
$heap='api-ms-win-crt-heap-l1-1-0.dll'
$provider=''
$symbols=@{}
foreach($line in $imports){
    if($line -match '^\s*Name:\s+(\S+)'){
        $provider=$Matches[1]
        if($provider -ieq 'msvcrt.dll'){throw 'Legacy CRT detected. Do not publish this DLL.'}
    }elseif ($line -match '^\s*Symbol:\s+(malloc|calloc|free|realloc)\s'){
        if($provider -ine $heap){throw "Unexpected heap provider $provider"}
        $symbols[$Matches[1]]=$true
    }
}
foreach($name in 'malloc','calloc','free'){
    if(!$symbols[$name]){throw "Missing verified UCRT import $name"}
}
Write-Output 'PASS shared Universal CRT heap imports and no legacy msvcrt dependency'
