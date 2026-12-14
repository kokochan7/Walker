$img="$sdk\..\imgui"
$flags=@('-std=c++17','-ffreestanding','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-stack-protector','-ffunction-sections','-fdata-sections','-fms-extensions','-O2','-DNDEBUG','-DIMGUI_DISABLE_WIN32_FUNCTIONS','-DIMGUI_DISABLE_FILE_FUNCTIONS','-DIMGUI_DISABLE_DEFAULT_SHELL_FUNCTIONS','-DIMGUI_DISABLE_DEFAULT_FONT','-DIMGUI_DISABLE_SSE','-Iinc',"-I$sdk","-I$img",'-Wno-unknown-pragmas','-Wno-deprecated-declarations')
function Build-Imgui {
foreach($name in @("imgui","imgui_draw","imgui_tables","imgui_widgets")){
& $cc @flags -c "$img\$name.cpp" -o "obj\$name.obj" 2> "$name.log"
if($LASTEXITCODE){Get-Content "$name.log" |Select-String 'error:'|Select-Object -First 15;throw 'ImGui compilation failed'}
}
}


