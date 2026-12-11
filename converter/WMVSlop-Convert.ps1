# WMVSlop Converter: turns any video Windows can play (MP4, MOV, MKV, AVI, WMV, ...) into the kind of .wmv the
# Xbox 360 dashboard plays smoothest: 1280x720, 30 fps, WMV9 video at a steady bitrate, WMA audio at 48 kHz.
#
# It uses Windows' own Media Foundation encoder (the one that made the user's working videos: their files
# carry "MediaFoundationVersion=2.112"), so nothing has to be installed. Windows N editions need the Media
# Feature Pack for it.
#
#   Drag video files onto WMVSlop-Convert.bat, or:
#   powershell -ExecutionPolicy Bypass -File WMVSlop-Convert.ps1 <video> [<video> ...] [-Quality 720p|1080p|480p]
#                                                                     [-Mbps 4] [-OutDir <folder>]
# Each result is written next to the original (or into -OutDir) as "<name> (360).wmv".
[CmdletBinding(PositionalBinding = $false)]
param(
    [Parameter(ValueFromRemainingArguments = $true)][string[]]$Files,
    [ValidateSet('720p', '1080p', '480p')][string]$Quality = '720p',
    [double]$Mbps = 4,
    [string]$OutDir
)

$ErrorActionPreference = 'Stop'
if (-not $Files -or $Files.Count -eq 0) {
    Write-Host 'Drag one or more video files onto WMVSlop-Convert.bat to convert them.'
    exit 1
}

Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null = [Windows.Storage.StorageFile, Windows.Storage, ContentType = WindowsRuntime]
$null = [Windows.Media.Transcoding.MediaTranscoder, Windows.Media.Transcoding, ContentType = WindowsRuntime]
$null = [Windows.Media.MediaProperties.MediaEncodingProfile, Windows.Media.MediaProperties, ContentType = WindowsRuntime]

# Windows Runtime calls are asynchronous; these wait for them.
$asTaskMethods = [System.WindowsRuntimeSystemExtensions].GetMethods() | Where-Object { $_.Name -eq 'AsTask' }
function Wait-Operation($operation, [Type]$resultType) {
    $method = $asTaskMethods | Where-Object {
        $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'
    } | Select-Object -First 1
    $task = $method.MakeGenericMethod($resultType).Invoke($null, @($operation))
    $task.Wait(-1) | Out-Null
    $task.Result
}
function Wait-ActionWithProgress($action, [string]$label) {
    $method = $asTaskMethods | Where-Object {
        $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncActionWithProgress`1'
    } | Select-Object -First 1
    $task = $method.MakeGenericMethod([double]).Invoke($null, @($action))
    while (-not $task.Wait(500)) {
        Write-Host -NoNewline "`r  $label ... "
    }
    if ($task.IsFaulted) { throw $task.Exception.InnerException }
    Write-Host "`r  $label ... done      "
}

$size = @{ '480p' = @(854, 480); '720p' = @(1280, 720); '1080p' = @(1920, 1080) }[$Quality]
$failed = 0
foreach ($file in $Files) {
    try {
        $source = (Resolve-Path -LiteralPath $file).Path
        $folder = if ($OutDir) { (Resolve-Path -LiteralPath $OutDir).Path } else { Split-Path -Parent $source }
        $name = [IO.Path]::GetFileNameWithoutExtension($source) + ' (360).wmv'
        Write-Host "$([IO.Path]::GetFileName($source)) -> $name"

        $sourceFile = Wait-Operation ([Windows.Storage.StorageFile]::GetFileFromPathAsync($source)) ([Windows.Storage.StorageFile])
        $target = Wait-Operation ([Windows.Storage.StorageFolder]::GetFolderFromPathAsync($folder)) ([Windows.Storage.StorageFolder])
        $output = Wait-Operation ($target.CreateFileAsync($name, [Windows.Storage.CreationCollisionOption]::ReplaceExisting)) ([Windows.Storage.StorageFile])

        # The exact kind of file that plays on the dashboard (the user's working videos, checked with ffprobe):
        # WMV9 Main ("WMV3") video and WMA 9 Standard ("WMA8" in Media Foundation, wmav2) audio. Left alone,
        # Windows picks VC-1 Advanced ("WVC1") and WMA Pro, which the dashboard has never been tried with.
        $profile = [Windows.Media.MediaProperties.MediaEncodingProfile]::CreateWmv([Windows.Media.MediaProperties.VideoEncodingQuality]::HD720p)
        $profile.Video.Subtype = 'WMV3'
        $profile.Video.Width = [uint32]$size[0]
        $profile.Video.Height = [uint32]$size[1]
        $rate = $profile.Video.FrameRate
        $rate.Numerator = 30
        $rate.Denominator = 1
        $profile.Video.Bitrate = [uint32]($Mbps * 1000000)
        $profile.Audio.Subtype = 'WMA8'
        $profile.Audio.SampleRate = 48000
        $profile.Audio.ChannelCount = 2
        $profile.Audio.BitsPerSample = 16
        $profile.Audio.Bitrate = 192000

        $transcoder = New-Object Windows.Media.Transcoding.MediaTranscoder
        $transcoder.HardwareAccelerationEnabled = $true
        $prepared = Wait-Operation ($transcoder.PrepareFileTranscodeAsync($sourceFile, $output, $profile)) ([Windows.Media.Transcoding.PrepareTranscodeResult])
        if (-not $prepared.CanTranscode) {
            throw "Windows can't convert this file: $($prepared.FailureReason)"
        }
        Wait-ActionWithProgress ($prepared.TranscodeAsync()) 'converting'
        $bytes = (Get-Item -LiteralPath (Join-Path $folder $name)).Length
        Write-Host ("  saved {0:N1} MB: {1}" -f ($bytes / 1MB), (Join-Path $folder $name))
    } catch {
        $failed++
        Write-Host "  FAILED: $($_.Exception.Message)" -ForegroundColor Red
    }
}
exit $failed
