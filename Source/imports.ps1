function New-Imports([string]$lib,[string]$functions){
    $sym=$functions.Trim() -split '\s+'
    @("LIBRARY $lib.dll","EXPORTS")+$sym | Set-Content "obj\$lib.def" -Encoding ascii
    & $lld -flavor link /lib /machine:x64 "/def:obj\$lib.def" "/out:obj\$lib.lib"
    if ($LASTEXITCODE) {throw "Failed to make import library $lib"}
}
New-Imports kernel32 'GetTickCount64 GetModuleFileNameW CreateFileW GetFileSize ReadFile CloseHandle ExitProcess GetStdHandle GetCommandLineA WriteFile MultiByteToWideChar'
New-Imports user32 'GetForegroundWindow GetAsyncKeyState GetClientRect GetWindowThreadProcessId ClientToScreen GetSystemMetrics SendInput'
New-Imports msvcrt 'malloc calloc free realloc memcpy memmove memset memcmp memchr strlen strcmp strncmp strchr strrchr strstr strcpy strncpy strcat strspn strcspn strtol strtoul atof atoi qsort abs printf fprintf vfprintf _vsnprintf sscanf sprintf fflush fclose _time64 _localtime64_s fabs sqrt ceil floor acos asin cos sin tan log log10 exp atan2 fmod pow'
New-Imports ucrtbase 'sqrtf ceilf floorf acosf asinf cosf sinf tanf logf log10f expf atan2f fmodf powf roundf round'
New-Imports ntdll '__chkstk'



