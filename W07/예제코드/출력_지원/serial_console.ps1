param(
    [Parameter(Mandatory = $true)][string]$Port,
    [int]$BaudRate = 115200
)

# Windows PowerShell: no Python or extra terminal package required.
$serial = New-Object System.IO.Ports.SerialPort
$serial.PortName = $Port
$serial.BaudRate = $BaudRate
$serial.DataBits = 8
$serial.Parity = [System.IO.Ports.Parity]::None
$serial.StopBits = [System.IO.Ports.StopBits]::One
$serial.Handshake = [System.IO.Ports.Handshake]::None
$serial.ReadTimeout = 500
try {
    $serial.Open()
    Write-Host "Listening on $Port at $BaudRate 8-N-1. Press Ctrl+C to stop."
    while ($true) {
        [Console]::Write($serial.ReadExisting())
        Start-Sleep -Milliseconds 50
    }
}
finally {
    if ($serial.IsOpen) { $serial.Close() }
    $serial.Dispose()
}
