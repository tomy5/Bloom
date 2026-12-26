$ErrorActionPreference = 'Stop'
Set-Location "$PSScriptRoot/.."
New-Item -ItemType Directory -Force build/windows | Out-Null
function Invoke-Clang {
    & clang++ -std=c++17 -O2 -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0A00 @args
    if ($LASTEXITCODE -ne 0) { throw 'Compilation failed' }
}
Invoke-Clang Core/Core.cpp Tests/Core.cpp -o build/core-test.exe
& ./build/core-test.exe
if ($LASTEXITCODE -ne 0) { throw 'Core tests failed' }
Get-Content Core/Fields.inc,Windows/Display.hlsl | Set-Content -Encoding ascii build/windows/Art.hlsl
Invoke-Clang Core/Core.cpp Windows/main.cpp -o build/windows/Bloom.exe '-Wl,/subsystem:windows,d3d11.lib,d3dcompiler.lib,dxgi.lib,shell32.lib,user32.lib,wtsapi32.lib,advapi32.lib,windowscodecs.lib,ole32.lib,gdi32.lib,comdlg32.lib'
$check = Start-Process build/windows/Bloom.exe -ArgumentList '--test' -Wait -PassThru
if ($check.ExitCode -ne 0) { throw 'HLSL compilation failed' }
Compress-Archive -Force -Path build/windows/Bloom.exe,build/windows/Art.hlsl -DestinationPath build/Bloom-Windows-x64.zip
