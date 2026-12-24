# 이 파일 위치를 기준으로 프로젝트를 찾아 BalanceEditor.html과 CSV, 언리얼을 이어 준다. 이 PC에서만 접속된다.
# 인수 없이: 편집기를 연다(탭을 모두 닫으면 종료). -Mode init|export|export-force|apply|apply-force: 화면 없이 동기화만 한다.
# -NoBrowser: 브라우저를 열지 않고 주소만 출력한다(점검용).
param([string]$Mode, [switch]$NoBrowser)
$ErrorActionPreference = 'Stop'
trap {
    if ($Mode -or $NoBrowser) { [Console]::Error.WriteLine("$_") }
    else { [void](New-Object -ComObject WScript.Shell).Popup("$_", 0, '밸런스 편집기', 16) }   # 창이 없으므로 메시지 상자로 알린다
    exit 1
}
$utf8 = New-Object Text.UTF8Encoding $false
$root = $PSScriptRoot
while ($root -and -not (Get-ChildItem -LiteralPath $root -Filter *.uproject)) { $root = Split-Path $root }
if (-not $root) { throw '상위 폴더에서 .uproject를 찾지 못했습니다.' }
$uproject = (Get-ChildItem -LiteralPath $root -Filter *.uproject | Select-Object -First 1).FullName
$schemaPath = Join-Path $PSScriptRoot 'schema.json'

function Get-EditorCommand {
    $version = ([IO.File]::ReadAllText($uproject) | ConvertFrom-Json).EngineAssociation
    $engine = (Get-ItemProperty "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$version" -ErrorAction SilentlyContinue).InstalledDirectory
    if (-not $engine) { $engine = (Get-ItemProperty 'HKCU:\Software\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue).$version }
    $exe = if ($engine) { Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe' }
    if (-not $exe -or -not (Test-Path -LiteralPath $exe)) { throw "언리얼 엔진($version)을 찾지 못했습니다." }
    $exe
}

function Test-EditorOpen {
    # 워크트리처럼 이름만 같은 다른 프로젝트는 제외한다. 경로를 알 수 없으면 열린 것으로 본다.
    $name = [regex]::Escape((Split-Path $uproject -Leaf))
    foreach ($process in Get-CimInstance Win32_Process -Filter "Name LIKE 'UnrealEditor%'") {
        if (-not $process.CommandLine) { return $true }
        $line = $process.CommandLine -replace '/', '\'
        if ($line -notmatch $name) { continue }
        if ($line.IndexOf($uproject, [StringComparison]::OrdinalIgnoreCase) -ge 0 -or $line -notmatch "[a-z]:\\[^:`"]*$name") { return $true }
    }
    $false
}

# unreal_sync.py를 돌리고 결과 메시지(JSON 문자열)를 돌려준다.
function Invoke-Sync([string]$syncMode) {
    if ($syncMode -notin 'init', 'export', 'export-force', 'apply', 'apply-force') { throw "모르는 모드: $syncMode" }
    # 열린 에디터가 옛 값을 다시 저장하지 않도록 에셋을 고치는 일은 에디터를 닫고 한다.
    if ($syncMode -notlike 'export*' -and (Test-EditorOpen)) {
        $script = (Join-Path $PSScriptRoot 'unreal_sync.py') -replace '\\', '/'
        return ConvertTo-Json -Compress @(@{ level = 'editor'; text = "py `"$script`" $syncMode" })
    }
    $exe = Get-EditorCommand
    $id = [guid]::NewGuid().ToString('N')
    $result = Join-Path $env:TEMP "balance_$id.json"
    $log = Join-Path $env:TEMP "balance_$id.log"
    $env:BALANCE_MODE = $syncMode; $env:BALANCE_RESULT = $result
    $script = (Join-Path $PSScriptRoot 'unreal_sync.py') -replace '\\', '/'
    $arguments = "`"$uproject`" -run=pythonscript -script=`"$script`" -EnablePlugins=PythonScriptPlugin -unattended -nullrhi -nosplash -nosound -abslog=`"$log`""
    # 공용 캐시를 잠깐 쓸 수 없으면 언리얼이 시작하다 꺼진다. 그때만 느리지만 캐시가 필요 없는 방식으로 다시 한다.
    foreach ($extra in '', ' -DDC-ForceMemoryCache') {
        $process = Start-Process $exe ($arguments + $extra) -WindowStyle Hidden -PassThru
        if (-not $process.WaitForExit(600000)) { $process.Kill(); throw '언리얼이 10분 안에 끝나지 않아 중단했습니다.' }
        if ((Test-Path -LiteralPath $result) -or -not (Select-String -LiteralPath $log -Pattern 'no writable nodes' -Quiet -ErrorAction SilentlyContinue)) { break }
    }
    if (-not (Test-Path -LiteralPath $result)) {
        $lines = if (Test-Path -LiteralPath $log) { (Get-Content -LiteralPath $log -Encoding UTF8 | Select-String 'Error|Fatal|could not be loaded' | Select-Object -Last 4) -join "`n" }
        throw "언리얼 실행에 실패했습니다. 에디터에서 프로젝트가 열리는지 확인하세요.`n$lines`n로그: $log"
    }
    $text = [IO.File]::ReadAllText($result, $utf8)
    Remove-Item -LiteralPath $result, $log -ErrorAction SilentlyContinue
    $text
}

if ($Mode) {
    [Console]::OutputEncoding = $utf8
    $messages = Invoke-Sync $Mode | ConvertFrom-Json
    if (-not $messages) { '바뀐 값이 없습니다.' }
    foreach ($message in $messages) {
        if ($message.level -eq 'editor') { "[editor] 이 프로젝트의 에디터가 열려 있습니다. 닫고 다시 실행하거나, 에디터 Output Log에 입력하세요: $($message.text)" }
        else { "[$($message.level)] $($message.text)" }
    }
    exit [int][bool]($messages | Where-Object level -in 'error', 'conflict', 'editor')
}

# schema.json에 있는 CSV만 읽고 쓴다.
function Get-CsvPath($index) {
    $groups = @(([IO.File]::ReadAllText($schemaPath, $utf8) | ConvertFrom-Json).groups)
    $path = [IO.Path]::GetFullPath((Join-Path $root $groups[[int]$index].csv))
    if (-not $path.StartsWith($root.TrimEnd('\') + '\', 'OrdinalIgnoreCase') -or $path -notlike '*.csv') { throw '프로젝트 밖의 파일입니다.' }
    $path
}

$probe = New-Object Net.Sockets.TcpListener ([Net.IPAddress]::Loopback, 0)
$probe.Start(); $port = $probe.LocalEndpoint.Port; $probe.Stop()
$listener = New-Object Net.HttpListener
$listener.Prefixes.Add("http://localhost:$port/")
$listener.Start()
if ($NoBrowser) { "http://localhost:$port/" } else { Start-Process "http://localhost:$port/" }

# 열린 탭이 없는 채로 이 시각이 지나면 종료한다. 새로고침은 탭이 바로 다시 열리므로 유지된다.
$tabs = New-Object Collections.Generic.HashSet[string]
$deadline = (Get-Date).AddMinutes(2)
$pending = $listener.GetContextAsync()
while ($tabs.Count -or (Get-Date) -lt $deadline) {
    if (-not $pending.Wait(500)) { continue }
    $context = $pending.Result
    $pending = $listener.GetContextAsync()
    $request = $context.Request; $response = $context.Response
    try {
        $body = [byte[]]@()
        $query = $request.Url.Query.TrimStart('?')
        $response.Headers['Cache-Control'] = 'no-store'
        $response.ContentType = 'text/plain; charset=utf-8'
        try {
            switch ("$($request.HttpMethod) $($request.Url.AbsolutePath)") {
                'GET /' { $response.ContentType = 'text/html; charset=utf-8'; $body = [IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'BalanceEditor.html')) }
                'GET /schema' { $body = [IO.File]::ReadAllBytes($schemaPath) }
                'GET /csv' {
                    # 엑셀에서 열려 있어도 읽을 수 있게 공유 모드로 연다.
                    $file = [IO.File]::Open((Get-CsvPath $query), 'Open', 'Read', 'ReadWrite')
                    $memory = New-Object IO.MemoryStream
                    try { $file.CopyTo($memory) } finally { $file.Dispose() }
                    $body = $memory.ToArray()
                }
                'PUT /csv' {
                    $memory = New-Object IO.MemoryStream
                    $request.InputStream.CopyTo($memory)
                    [IO.File]::WriteAllBytes((Get-CsvPath $query), $memory.ToArray())
                }
                # PUT은 다른 사이트에서 보낼 수 없으므로 실행 요청도 PUT으로만 받는다.
                'PUT /sync' { $body = $utf8.GetBytes((Invoke-Sync $query)) }
                'POST /open' { [void]$tabs.Add($query) }
                'POST /close' { if ($tabs.Remove($query)) { $deadline = (Get-Date).AddSeconds(5) } }
                default { $response.StatusCode = 404 }
            }
        } catch {
            $response.StatusCode = 500
            $body = $utf8.GetBytes($_.Exception.GetBaseException().Message)
        }
        $response.ContentLength64 = $body.Length
        $response.OutputStream.Write($body, 0, $body.Length)
    } catch {} finally { try { $response.Close() } catch {} }
}
$listener.Stop()
