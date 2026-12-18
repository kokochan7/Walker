function New-Imports([string]$lib,[string]$functions){
    $sym=$functions.Trim() -split '\s+'
    @("LIBRARY $lib.dll","EXPORTS")+$sym | Set-Content "obj\$lib.def" -Encoding ascii
    & $lld -flavor link /lib /machine:x64 "/def:obj\$lib.def" "/out:obj\$lib.lib"
    if ($LASTEXITCODE) {throw "Failed to make import library $lib"}
}
New-Imports kernel32 'GetPrivateProfileIntW WritePrivateProfileStringW GetTickCount64 GetModuleFileNameW CreateFileW GetFileSize ReadFile CloseHandle OpenFileMappingW MapViewOfFile UnmapViewOfFile CreateFileMappingW ExitProcess GetStdHandle GetCommandLineA WriteFile MultiByteToWideChar CreateThread WaitForSingleObject CreateEventW SetEvent Sleep InitializeSRWLock AcquireSRWLockExclusive ReleaseSRWLockExclusive'
New-Imports user32 'GetForegroundWindow GetAsyncKeyState GetClientRect GetWindowThreadProcessId ClientToScreen GetSystemMetrics MapVirtualKeyW SendInput'
# Share the host's Universal CRT heap for all buffers that can cross ImGui contexts.
New-Imports api-ms-win-crt-heap-l1-1-0 'malloc calloc free realloc'
New-Imports ucrtbase '__stdio_common_vsprintf __stdio_common_vsscanf memcpy memmove memset memcmp memchr strlen strcmp strncmp strchr strrchr strstr strcpy strncpy strcat strspn strcspn strtol strtoul atof atoi qsort abs fflush fclose _time64 _localtime64_s fabs sqrt ceil floor acos asin cos sin tan log log10 exp atan2 fmod pow sqrtf ceilf floorf acosf asinf cosf sinf tanf logf log10f expf atan2f fmodf powf roundf round'
New-Imports ntdll '__chkstk'
