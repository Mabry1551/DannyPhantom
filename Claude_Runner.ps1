# Danny Phantom - Claude runner
# Start it with Start_Claude_Runner.bat and leave the window open. It opens the editor, and when Claude
# asks for a rebuild it saves and closes the editor, builds the C++, and opens the editor again.
# Claude sends commands by writing "<id> <COMMAND>" to Saved\ClaudeBridge\runner\request.txt:
#   OPEN     open the editor if it is not running
#   CLOSE    save everything and close the editor
#   BUILD    CLOSE, remove queued files, build the C++, OPEN (on failure, waits for the next BUILD)
#   RESTART  CLOSE then OPEN
# Close this window to stop the runner. Nothing else on the PC is touched.

$ErrorActionPreference = 'Continue'
$Root    = $PSScriptRoot
$Project = Join-Path $Root 'DannyPhantom.uproject'
$Bridge  = Join-Path $Root 'Saved\ClaudeBridge'
$RunDir  = Join-Path $Bridge 'runner'
$Inbox   = Join-Path $Bridge 'inbox'
$BuildLog = Join-Path $Root 'Saved\Logs\Claude_Build.log'
New-Item -ItemType Directory -Force -Path $RunDir, $Inbox, (Join-Path $Root 'Saved\Logs') | Out-Null
$Host.UI.RawUI.WindowTitle = 'Danny Phantom - Claude runner (leave open)'

$UE = $null
foreach ($c in @('C:\Users\dakot\Epic Games\UE_5.8', 'B:\UE_5.8', 'C:\Program Files\Epic Games\UE_5.8', 'D:\UE_5.8', 'D:\Epic Games\UE_5.8')) {
    if (Test-Path (Join-Path $c 'Engine\Build\BatchFiles\Build.bat')) { $UE = $c; break }
}
if (-not $UE) {
    $reg = Get-ItemProperty 'HKLM:\SOFTWARE\EpicGames\Unreal Engine\5.8' -ErrorAction SilentlyContinue
    if ($reg) { $UE = $reg.InstalledDirectory }
}
if (-not $UE) { Write-Host 'Could not find Unreal Engine 5.8. Edit the paths at the top of Claude_Runner.ps1.'; Read-Host 'Press Enter to close'; exit 1 }
$EditorExe = Join-Path $UE 'Engine\Binaries\Win64\UnrealEditor.exe'

function Log($msg) {
    $line = "[{0}] {1}" -f (Get-Date -Format 'HH:mm:ss'), $msg
    Write-Host $line
    Add-Content -Path (Join-Path $RunDir 'runner.log') -Value $line
    Set-Content -Path (Join-Path $RunDir 'status.txt') -Value ("{0} {1}" -f (Get-Date -Format s), $msg)
}

function Get-EditorPid {
    $p = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" -ErrorAction SilentlyContinue |
         Where-Object { $_.CommandLine -like '*DannyPhantom.uproject*' } | Select-Object -First 1
    if ($p) { return [int]$p.ProcessId } else { return $null }
}

function Open-Editor {
    if (Get-EditorPid) { Log 'Editor already open'; return 'OK already open' }
    Start-Process -FilePath $EditorExe -ArgumentList ('"{0}"' -f $Project) | Out-Null
    Log 'Opening the editor'
    return 'OK opening'
}

function Close-Editor {
    $editorPid = Get-EditorPid
    if (-not $editorPid) { return 'OK not running' }
    $refused = Join-Path $RunDir 'close_refused.txt'
    Remove-Item $refused -ErrorAction SilentlyContinue
    $refusedPy = $refused -replace '\\', '/'
    $job = "import os, unreal`n" +
           "if unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor():`n" +
           "    open('$refusedPy', 'w').write('play mode')`n" +
           "else:`n" +
           "    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)`n" +
           "    unreal.SystemLibrary.quit_editor()`n"
    $tmp = Join-Path $Inbox '000_runner_close.py.tmp'
    Set-Content -Path $tmp -Value $job -Encoding ASCII
    Move-Item -Force $tmp (Join-Path $Inbox '000_runner_close.py')
    Log 'Saving and closing the editor'
    for ($i = 0; $i -lt 180; $i++) {
        Start-Sleep -Seconds 1
        if (Test-Path $refused) { Log 'Editor is in Play mode - not closing'; return 'FAILED play mode' }
        if (-not (Get-Process -Id $editorPid -ErrorAction SilentlyContinue)) {
            Start-Sleep -Seconds 2
            # closed some other way (e.g. by hand) before it ran the close job: drop the job, or the next editor would run it and close at once
            Remove-Item (Join-Path $Inbox '000_runner_close.py') -ErrorAction SilentlyContinue
            Log 'Editor closed'; return 'OK closed'
        }
    }
    Log 'Editor did not close within 3 minutes'
    return 'FAILED editor did not close'
}

function Remove-Queued {
    $list = Join-Path $Bridge 'pending_delete.txt'
    if (-not (Test-Path $list)) { return }
    $n = 0
    foreach ($rel in Get-Content $list) {
        $rel = $rel.Trim()
        if ($rel) { $f = Join-Path $Root $rel; if (Test-Path $f) { Remove-Item -Force $f; $n++ } }
    }
    Move-Item -Force $list (Join-Path $Bridge 'pending_delete.done.txt')
    Log "Removed $n queued files"
}

function Build-Code {
    Log 'Building the C++...'
    & (Join-Path $UE 'Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe') -projectfiles "-project=$Project" -game -rocket -progress *> $BuildLog
    & cmd.exe /c ('"{0}" DannyPhantomEditor Win64 Development "-Project={1}" -WaitMutex >> "{2}" 2>&1' -f (Join-Path $UE 'Engine\Build\BatchFiles\Build.bat'), $Project, $BuildLog)
    $ok = ($LASTEXITCODE -eq 0)
    Set-Content -Path (Join-Path $Bridge 'build_status.txt') -Value ("{0} {1}" -f ($(if ($ok) { 'OK' } else { 'FAILED' })), (Get-Date -Format s))
    if ($ok) { Log 'Build succeeded' } else { Log 'BUILD FAILED - Claude will read Saved\Logs\Claude_Build.log' }
    return $ok
}

Log "Runner started. Engine: $UE"
if (-not $env:DP_RUNNER_RELOADED) { [void](Open-Editor) }
$env:DP_RUNNER_RELOADED = '1'
$lastId = ''
$doneFile = Join-Path $RunDir 'done.txt'
if (Test-Path $doneFile) { $lastId = ((Get-Content $doneFile -TotalCount 1) -split ' ')[0] }

$selfStamp = (Get-Item $PSCommandPath).LastWriteTimeUtc
while ($true) {
    if ((Get-Item $PSCommandPath).LastWriteTimeUtc -ne $selfStamp) {
        Log 'Runner script was updated - reloading'
        & powershell -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath
        exit
    }
    $reqFile = Join-Path $RunDir 'request.txt'
    if (Test-Path $reqFile) {
        $req = (Get-Content $reqFile -TotalCount 1)
        if ($req) {
            $parts = $req.Trim() -split '\s+'
            $id = $parts[0]; $cmd = if ($parts.Count -gt 1) { $parts[1].ToUpper() } else { '' }
            if ($id -and $id -ne $lastId) {
                Log "Request $id : $cmd"
                $result = switch ($cmd) {
                    'OPEN'    { Open-Editor }
                    'CLOSE'   { Close-Editor }
                    'RESTART' { $c = Close-Editor; if ($c -like 'OK*') { Open-Editor } else { $c } }
                    'BUILD'   {
                        $c = Close-Editor
                        if ($c -notlike 'OK*') { $c }
                        else { Remove-Queued; if (Build-Code) { [void](Open-Editor); 'OK built' } else { 'FAILED build' } }
                    }
                    default   { "FAILED unknown command '$cmd'" }
                }
                Set-Content -Path $doneFile -Value "$id $result"
                $lastId = $id
            }
        }
    }
    Start-Sleep -Seconds 2
}
