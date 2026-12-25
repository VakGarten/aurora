# Recria a arte e o som. Uso: build.ps1 -proj <pasta do jogo> -prev <pasta de amostras> -what hero,tiles,...
param($proj,$prev,$what,$exe="$env:TEMP\gerador_aurora.exe")
$ErrorActionPreference='Stop'
$src=Get-ChildItem "$proj\ferramentas\*.cs" | % FullName
$csc="$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
& $csc /nologo /optimize+ /platform:x64 /r:System.Drawing.dll "/out:$exe" $src
if($LASTEXITCODE -ne 0){ exit 1 }
& $exe $proj $prev $what
