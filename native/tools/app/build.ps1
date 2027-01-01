# 윈도우용 설치 파일을 만든다: release\SHADOWS-Setup.exe 와, 켜져 있는 게임이 새 버전을 알아보는 목록 app.json
# 게임은 C++ 로 만든 것이고, 설치 창만 윈도우에 들어 있는 C# 컴파일러로 만든다. 버전은 native\src\net\care.cpp 의 VERSION 을 따른다
#   powershell -ExecutionPolicy Bypass -File native\tools\app\build.ps1 [-Quick]
param([switch]$Quick) # -Quick: 꾸러미(game.pak)를 다시 굽지 않는다
$ErrorActionPreference = 'Stop'
[Console]::OutputEncoding = [Text.Encoding]::UTF8
$here = $PSScriptRoot; $native = Split-Path (Split-Path $here); $root = Split-Path $native
$note = Join-Path $native 'out.txt'
$made = if (Test-Path $note) { [IO.File]::ReadAllText($note).Trim() } else { Join-Path $native 'build' }
$out = Join-Path $made 'release'; $tmp = Join-Path $made 'setup'
$utf = New-Object Text.UTF8Encoding($false)
$version = [regex]::Match([IO.File]::ReadAllText((Join-Path $native 'src\net\care.cpp')), 'VERSION = "([\d.]+)"').Groups[1].Value
if (!$version) { throw '버전을 읽지 못했습니다' }
$news = @([IO.File]::ReadAllLines((Join-Path $here 'news.txt'), $utf) | Where-Object { $_.Trim() }) # 첫 줄은 버전, 그다음은 업데이트 창에 보일 바뀐 점 한 줄씩
if ($news[0] -ne $version) { throw "news.txt 의 첫 줄이 $version 이 아닙니다. 바뀐 점을 새로 적으세요" }
$news = @($news | Select-Object -Skip 1)
New-Item -ItemType Directory -Force $tmp, $out | Out-Null
Add-Type -AssemblyName System.Drawing
$hash = { param($f) (Get-FileHash $f -Algorithm SHA256).Hash.ToLower() }

# 아이콘: 앱 아이콘 그림을 윈도우가 쓰는 크기마다 줄여 한 파일에 담는다
$ico = Join-Path $tmp 'icon.ico'
$src = [Drawing.Image]::FromFile((Join-Path $root 'public\icons\crest-512.png'))
$pics = foreach ($s in 16, 20, 24, 32, 40, 48, 64, 128, 256) {
  $b = New-Object Drawing.Bitmap $s, $s
  $g = [Drawing.Graphics]::FromImage($b); $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'; $g.DrawImage($src, 0, 0, $s, $s); $g.Dispose()
  $m = New-Object IO.MemoryStream; $b.Save($m, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
  , @($s, $m.ToArray())
}
$src.Dispose()
$w = New-Object IO.BinaryWriter ([IO.File]::Create($ico))
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$pics.Count)
$at = 6 + 16 * $pics.Count
foreach ($p in $pics) { $w.Write([byte]($p[0] % 256)); $w.Write([byte]($p[0] % 256)); $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$p[1].Length); $w.Write([uint32]$at); $at += $p[1].Length }
foreach ($p in $pics) { $w.Write([byte[]]$p[1]) }
$w.Dispose()

# 게임: 아이콘, 이름, 버전, 꾸러미의 지문을 넣어 묶는다
Copy-Item (Join-Path $here 'app.manifest') $tmp
$nums = $version.Replace('.', ',') + ',0'
$rc = "1 ICON `"icon.ico`"`n1 24 `"app.manifest`"`n1 VERSIONINFO`nFILEVERSION $nums`nPRODUCTVERSION $nums`nFILEOS 0x40004`nFILETYPE 1`n{`n BLOCK `"StringFileInfo`"`n {`n  BLOCK `"041204B0`"`n  {`n   VALUE `"FileDescription`", `"SHADOWS`"`n   VALUE `"ProductName`", `"SHADOWS`"`n   VALUE `"CompanyName`", `"SHADOWS`"`n   VALUE `"FileVersion`", `"$version`"`n   VALUE `"ProductVersion`", `"$version`"`n  }`n }`n BLOCK `"VarFileInfo`" { VALUE `"Translation`", 0x412, 0x4B0 }`n}`n"
[IO.File]::WriteAllText((Join-Path $tmp 'app.rc'), $rc, $utf)
$zig = node (Join-Path $native 'tools\build.mjs') --where
Push-Location $tmp
try { & $zig rc app.rc app.res; $bad = $LASTEXITCODE } finally { Pop-Location }
if ($bad) { throw '게임의 아이콘과 버전을 만들지 못했습니다' }
Copy-Item (Join-Path $tmp 'app.res') $made -Force
if (!$Quick) { node (Join-Path $native 'tools\pack.mjs') | Select-Object -Last 2; if ($LASTEXITCODE) { throw '게임 꾸러미를 굽지 못했습니다' } }
$pak = Join-Path $made 'game.pak'; $seal = Join-Path $made 'seal.hpp'; $line = "#define SEAL_PAK `"$(& $hash $pak)`"`n"
if (!(Test-Path $seal) -or [IO.File]::ReadAllText($seal) -ne $line) { [IO.File]::WriteAllText($seal, $line, $utf) }
node (Join-Path $native 'tools\build.mjs') game | Select-Object -Last 1
if ($LASTEXITCODE) { throw '게임을 컴파일하지 못했습니다' }
if (![Text.Encoding]::ASCII.GetString([IO.File]::ReadAllBytes((Join-Path $made 'SHADOWS.exe'))).Contains((& $hash $pak))) { throw '꾸러미의 지문이 게임에 들어 있지 않습니다' }
Copy-Item (Join-Path $made 'SHADOWS.exe'), $pak $out -Force
$exe = Join-Path $out 'SHADOWS.exe'; $pak = Join-Path $out 'game.pak'; $papers = Join-Path $native 'licenses.txt'

# 설치 창
$info = Join-Path $tmp 'info.cs'
$text = "using System.Reflection;`n[assembly: System.Runtime.Versioning.TargetFramework(`".NETFramework,Version=v4.6.2`")]`n[assembly: AssemblyTitle(`"SHADOWS`")]`n[assembly: AssemblyProduct(`"SHADOWS`")]`n[assembly: AssemblyCompany(`"SHADOWS`")]`n[assembly: AssemblyVersion(`"$version.0`")]`n[assembly: AssemblyFileVersion(`"$version.0`")]`n"
[IO.File]::WriteAllText($info, $text)
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$setup = Join-Path $out 'SHADOWS-Setup.exe'
$parts = @("/resource:$exe,app.exe", "/resource:$pak,game.pak", "/resource:$papers,licenses.txt", "/resource:$ico,icon.ico") + @('back.jpg', 'logo.png', 'go.png', 'go-hot.png' | ForEach-Object { "/resource:$(Join-Path $here "art\$_"),$_" })
& $csc '/nologo' '/target:winexe' '/platform:x64' '/optimize+' '/codepage:65001' "/win32icon:$ico" "/win32manifest:$(Join-Path $here 'app.manifest')" '/r:System.Windows.Forms.dll' '/r:System.Drawing.dll' '/r:Microsoft.CSharp.dll' "/out:$setup" $parts $info (Join-Path $here 'setup.cs')
if ($LASTEXITCODE) { throw '설치 파일을 만들지 못했습니다' }

# 게임과 SHADOW.net 이 보는 목록. 파일은 깃허브의 릴리스(v버전)에 올리고, 이 목록은 public\app.json 에 넣어 공개한다
$from = "https://github.com/gunhe7/seven-shadows/releases/download/v$version"
$file = { param($f) "    { `"name`": `"$(Split-Path $f -Leaf)`", `"url`": `"$from/$(Split-Path $f -Leaf)`", `"size`": $((Get-Item $f).Length), `"sha256`": `"$(& $hash $f)`" }" }
$notes = ($news | ForEach-Object { '    "' + $_.Replace('\', '\\').Replace('"', '\"') + '"' }) -join ",`n"
$list = "{`n  `"version`": `"$version`",`n  `"setup`": $((Get-Item $setup).Length),`n  `"notes`": [`n$notes`n  ],`n  `"files`": [`n$(& $file $exe),`n$(& $file $pak)`n  ]`n}`n"
[IO.File]::WriteAllText((Join-Path $out 'app.json'), $list, $utf)
Remove-Item -Recurse -Force $tmp
'{0}  {1:N1}MB  {2}' -f $setup, ((Get-Item $setup).Length / 1MB), (& $hash $setup)
