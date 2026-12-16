param([ValidatePattern('^COM[0-9]+$')][string]$Port = 'COM9')

$ErrorActionPreference = 'Stop'

function Read-V3SerialLineUntil {
    param(
        [IO.Ports.SerialPort]$Serial,
        [string]$Pattern,
        [int]$TimeoutSeconds
    )
    $timer = [Diagnostics.Stopwatch]::StartNew()
    while ($timer.Elapsed.TotalSeconds -lt $TimeoutSeconds) {
        try {
            $line = $Serial.ReadLine().Trim()
        } catch [TimeoutException] {
            continue
        }
        if ($line) { Write-Host $line }
        if ($line -match $Pattern) { return $line }
    }
    throw "No expected reply from $($Serial.PortName) within $TimeoutSeconds seconds."
}

$serial = [IO.Ports.SerialPort]::new($Port, 115200, 'Even', 8, 'One')
try {
    $serial.DtrEnable = $false
    $serial.RtsEnable = $false
    $serial.Handshake = 'None'
    $serial.ReadTimeout = 250
    $serial.WriteTimeout = 1000
    $serial.Open()
    Start-Sleep -Milliseconds 1700
    $serial.DiscardInBuffer()
    $serial.Write(([string][char]10) + 'CHECK' + [char]10)
    $check = Read-V3SerialLineUntil -Serial $serial -Pattern 'CHECK (OK|FAILED), bridge off$' -TimeoutSeconds 4
    if ($check -notmatch '^CHECK OK, bridge off$') {
        throw 'CHECK did not pass. TURN90 was not sent.'
    }
    $serial.Write('TURN90' + [char]10)
    $result = Read-V3SerialLineUntil -Serial $serial -Pattern '\| phase steps=|Use CHECK or reset' -TimeoutSeconds 20
    if ($result -notmatch '^DONE \| phase steps=50/50 \|') {
        throw 'The firmware did not report completion of all 50 steps.'
    }
} finally {
    $serial.Dispose()
}
