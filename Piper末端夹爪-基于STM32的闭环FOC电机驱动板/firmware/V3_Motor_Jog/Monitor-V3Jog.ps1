param([ValidatePattern('^COM[0-9]+$')][string]$Port = 'COM9')

$ErrorActionPreference = 'Stop'
$serial = [IO.Ports.SerialPort]::new($Port, 115200, [IO.Ports.Parity]::Even, 8, [IO.Ports.StopBits]::One)
try {
    $serial.Handshake = [IO.Ports.Handshake]::None
    $serial.DtrEnable = $false
    $serial.RtsEnable = $false
    $serial.Open()
    Write-Host "Monitoring $Port at 115200 8E1. Stop the task to release the port."
    while ($true) {
        $incoming = $serial.ReadExisting()
        if ($incoming.Length -gt 0) { [Console]::Write($incoming) }
        Start-Sleep -Milliseconds 50
    }
} finally {
    $serial.Dispose()
}
