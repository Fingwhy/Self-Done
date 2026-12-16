param(
    [string]$LlvmBin,
    [string]$ArmClang = 'armclang.exe'
)

$ErrorActionPreference = 'Stop'
$linker = 'ld.lld.exe'
$objcopy = 'llvm-objcopy.exe'
if ($LlvmBin) {
    $linker = Join-Path $LlvmBin $linker
    $objcopy = Join-Path $LlvmBin $objcopy
}
$buildDir = Join-Path ([IO.Path]::GetTempPath()) ('v3can-' + [guid]::NewGuid().ToString('N'))
New-Item -Path $buildDir -ItemType Directory | Out-Null
try {
    foreach ($unit in 'startup','main') {
        & $ArmClang --target=arm-arm-none-eabi -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -ffreestanding -Wall -Wextra -Werror -c "$PSScriptRoot/$unit.c" -o "$buildDir/$unit.o"
        if ($LASTEXITCODE) { throw "CAN firmware compilation failed: $unit.c" }
    }
    & $linker -T "$PSScriptRoot/flash.ld" --gc-sections "$buildDir/startup.o" "$buildDir/main.o" -o "$buildDir/V3_J6_FINAL.elf"
    if ($LASTEXITCODE) { throw 'CAN firmware linking failed.' }
    & $objcopy -O ihex "$buildDir/V3_J6_FINAL.elf" "$buildDir/V3_J6_FINAL.hex"
    if ($LASTEXITCODE) { throw 'HEX generation failed.' }
    Copy-Item -LiteralPath "$buildDir/V3_J6_FINAL.hex" -Destination "$PSScriptRoot/V3_J6_FINAL.hex"
} finally {
    Remove-Item -LiteralPath "$buildDir/V3_J6_FINAL.hex","$buildDir/V3_J6_FINAL.elf","$buildDir/startup.o","$buildDir/main.o" -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $buildDir
}
