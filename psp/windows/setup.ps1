# Opened by "Build Ratchet.bat": asks for your disc and a folder, downloads portable Python and runs psp/tools/build.py.
# Installs nothing on Windows: everything stays in the work folder, which you can delete afterwards.
param([string]$Disc, [string]$Output, [string]$Work = "$env:SystemDrive\ratchet-psp-build", [switch]$Yes)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
[Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
Add-Type -AssemblyName System.Windows.Forms

$python = @{ url = 'https://www.python.org/ftp/python/3.13.17/python-3.13.17-embed-amd64.zip'; sha = '9e35319bffedab8b36ad44d8f377cb4f1733bcec257a0b6d04d94f01486ddb38'; file = 'python.zip' }
$wheels = @(
    @{ name = 'Pillow (7 MB)'; url = 'https://files.pythonhosted.org/packages/d7/ed/1b16fb66a37e1b9e41370b93b2c614c7da761a5b2a41dc333f7af4639962/pillow-13.0.0-cp313-cp313-win_amd64.whl'; sha = '9dda0788a9932776a75d8bcc020076edc308ce2508b51f6739a45e3158b3fc42'; file = 'pillow.zip' },
    @{ name = 'NumPy (12 MB)'; url = 'https://files.pythonhosted.org/packages/45/74/bb9161943fb65caf24e4bb04c788f5c7815e6cb78ac595e7f46781033c82/numpy-2.5.5-cp313-cp313-win_amd64.whl'; sha = 'e0608d1585557b68dcb6a70a41654f7536567960afad79d91752d2863b242b68'; file = 'numpy.zip' },
    @{ name = 'ffmpeg (37 MB)'; url = 'https://files.pythonhosted.org/packages/d9/07/73b19acba7237928a8199c5526d9370b842bf51db457c4cbe835d7d2b9cd/imageio_ffmpeg-0.8.2-py3-none-win_amd64.whl'; sha = 'c5d528e1daa9c17c71d7a600c31e1a0983ca739a20dd014159b2b7431b0b1ea7'; file = 'ffmpeg.zip' },
    @{ name = 'the C compiler Zig (97 MB)'; url = 'https://files.pythonhosted.org/packages/c8/6c/2013114fa780f0cf490cdc98bdd5bf7dce706a5dbd86e50ec4132cf7d4b1/ziglang-0.17.1-py3-none-win_amd64.whl'; sha = '69c3dfc3aff6a297ec4017aa904782c0e450eb988982d7f675d83edce27526fb'; file = 'zig.zip' }
)

function Get-Verified($item, $name) {
    $target = Join-Path "$Work\downloads" $item.file
    if (-not ((Test-Path $target) -and (Get-FileHash $target -Algorithm SHA256).Hash -eq $item.sha)) {
        Write-Host "  downloading $name"
        Invoke-WebRequest $item.url -OutFile $target -UseBasicParsing
        if ((Get-FileHash $target -Algorithm SHA256).Hash -ne $item.sha) {
            Remove-Item $target
            throw "The download of $name does not match the expected file, so it was discarded. Please try again."
        }
    }
    $target
}

try {
    Write-Host "Ratchet & Clank for PSP`n"
    if (-not [Environment]::Is64BitOperatingSystem) { throw '64-bit Windows is required.' }
    if (-not $Disc) {
        Write-Host 'Choose your disc image (Europe, SCES-509.16).'
        $d = New-Object Windows.Forms.OpenFileDialog
        $d.Title = 'Your Ratchet & Clank disc image (Europe)'
        $d.Filter = 'Disc image (*.iso)|*.iso'
        if ($d.ShowDialog() -ne 'OK') { Write-Host 'Cancelled.'; exit 1 }
        $Disc = $d.FileName
    }
    if (-not $Output) {
        Write-Host 'Choose where to put the RATCHET folder.'
        $c = New-Object Windows.Forms.FolderBrowserDialog
        $c.Description = 'Where to put the RATCHET folder (3 GB)'
        if ($c.ShowDialog() -ne 'OK') { Write-Host 'Cancelled.'; exit 1 }
        $Output = $c.SelectedPath
    }
    if (-not $Yes -and -not (Test-Path "$Work\pspdev\ready")) {
        Write-Host "`nThe first run downloads about 330 MB: Python, three of its libraries, ffmpeg, two compilers and MSYS2."
        Write-Host "They stay in $Work, which you can delete later."
        if ((Read-Host 'Continue? (y/n)') -notmatch '^[yYsS]') { Write-Host 'Cancelled.'; exit 1 }
    }
    New-Item -ItemType Directory -Force "$Work\downloads" | Out-Null
    $py = "$Work\python"
    if (-not (Test-Path "$py\ready")) {
        $a = Get-Verified $python 'Python (11 MB)'
        $b = foreach ($w in $wheels) { Get-Verified $w $w.name }
        if (Test-Path $py) { Remove-Item $py -Recurse -Force }
        Expand-Archive $a $py
        foreach ($w in $b) { Expand-Archive $w $py -Force }
        Remove-Item "$py\python*._pth"   # with that file Python does not look for modules next to each script
        Set-Content "$py\ready" 'ok'
        Remove-Item (@($a) + $b)
    }
    $env:PYTHONUTF8 = '1'
    & "$py\python.exe" (Join-Path $PSScriptRoot '..\tools\build.py') $Disc $Output --work $Work
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    Write-Host "If you will not build it again, you can delete $Work."
    if (-not $Yes) { Invoke-Item (Join-Path $Output 'RATCHET') }
} catch {
    Write-Host "`nThe build failed.`n$($_.Exception.Message)"
    exit 1
}
