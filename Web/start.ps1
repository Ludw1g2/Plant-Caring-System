$ErrorActionPreference = 'Stop'
Set-Location -LiteralPath $PSScriptRoot
$pythonCandidates = @('F:\anaconda3\python.exe', 'python.exe', 'py.exe')
$dashboardPython = $null
foreach ($candidate in $pythonCandidates) {
    if (Get-Command $candidate -ErrorAction SilentlyContinue) {
        & $candidate -c "import serial" 2>$null
        if ($LASTEXITCODE -eq 0) { $dashboardPython = $candidate; break }
    }
}
if (-not $dashboardPython) {
    throw 'Python with pyserial is required. Install with python -m pip install -r requirements.txt'
}
Write-Host 'Open http://127.0.0.1:8765 in your browser. Press Ctrl+C to stop.'
& $dashboardPython (Join-Path $PSScriptRoot 'server.py')
