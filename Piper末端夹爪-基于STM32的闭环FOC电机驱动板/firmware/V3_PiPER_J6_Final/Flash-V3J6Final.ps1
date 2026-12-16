param(
    [ValidatePattern('^COM[0-9]+$')][string]$Port = 'COM9',
    [string]$Programmer = (Join-Path $env:LOCALAPPDATA 'stm32cube\bundles\programmer\2.24.0+st.1\bin\STM32_Programmer_CLI.exe')
)
$ErrorActionPreference = 'Stop'
$firmware = Join-Path $PSScriptRoot 'V3_J6_FINAL.hex'
if (!(Test-Path -LiteralPath $programmer)) { throw "CubeProgrammer 2.24.0 bundle missing: $programmer" }
if (!(Test-Path -LiteralPath $firmware)) { throw "Firmware missing: $firmware" }
if ([IO.Ports.SerialPort]::GetPortNames() -notcontains $Port) { throw "Serial port unavailable: $Port" }

$tempDirectory = Join-Path $env:TEMP ("v3-j6-final-" + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $tempDirectory | Out-Null
try {
    Copy-Item -LiteralPath $firmware -Destination (Join-Path $tempDirectory 'v3final.hex')
    Push-Location $tempDirectory
    try {
        & $programmer -c "port=$Port" br=115200 P=EVEN -d v3final.hex -v
        if ($LASTEXITCODE -ne 0) { throw "CubeProgrammer failed with exit code $LASTEXITCODE." }
    } finally { Pop-Location }
} finally {
    Remove-Item -LiteralPath (Join-Path $tempDirectory 'v3final.hex') -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $tempDirectory
}
