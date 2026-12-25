param([string]$Compilador = '', [switch]$Conferir)
$ErrorActionPreference = 'Stop'
$casa = Split-Path $PSScriptRoot
$pasta = Join-Path $casa 'shaders'
if (-not $Compilador) {
	$lugares = @()
	if ($env:VULKAN_SDK) { $lugares += "$env:VULKAN_SDK\Bin\glslc.exe" }
	$lugares += Get-ChildItem 'C:\VulkanSDK\*\Bin\glslc.exe', "${env:ProgramFiles(x86)}\Android\AndroidNDK\*\shader-tools\windows-x86_64\glslc.exe", "$env:LOCALAPPDATA\Android\Sdk\ndk\*\shader-tools\windows-x86_64\glslc.exe" -ErrorAction SilentlyContinue | ForEach-Object FullName
	$Compilador = $lugares | Where-Object { Test-Path $_ } | Select-Object -Last 1
}
if (-not $Compilador) { throw 'Falta o glslc.exe. Ele vem com o Vulkan SDK e com o Android NDK.' }
$comum = [IO.File]::ReadAllText("$pasta\comum.glsl")
$obra = Join-Path $env:TEMP ('aurora_spv_' + $PID)
New-Item -ItemType Directory -Force $obra | Out-Null
$lista = @()
foreach ($arquivo in Get-ChildItem "$pasta\*.glsl" | Where-Object Name -ne 'comum.glsl') {
	$corpo = [IO.File]::ReadAllText($arquivo.FullName)
	foreach ($m in [regex]::Matches($corpo, '(?m)^void ((?:ps|vs)_\w+)\(\)')) {
		$nome = $m.Groups[1].Value
		$vertice = $nome.StartsWith('vs_')
		$texto = "#version 450 core`n" + $(if ($vertice) { "#define VERTEX`n" } else { '' }) + $comum + "`n" + $corpo + "`nvoid main() { $nome(); }`n"
		$tipo = if ($vertice) { 'vert' } else { 'frag' }
		[IO.File]::WriteAllText("$obra\$nome.$tipo", $texto, (New-Object Text.UTF8Encoding $false))
		$lista += [pscustomobject]@{ Nome = $nome; Fonte = "$obra\$nome.$tipo"; Saida = "$obra\$nome.spv" }
	}
}
$erros = 0
$lista | ForEach-Object { $_ | Add-Member Tarefa (Start-Process -FilePath $Compilador -ArgumentList "--target-env=vulkan1.3 -O -o `"$($_.Saida)`" `"$($_.Fonte)`"" -PassThru -WindowStyle Hidden -RedirectStandardError "$($_.Saida).txt") }
foreach ($x in $lista) {
	$x.Tarefa.WaitForExit()
	if (-not (Test-Path $x.Saida)) { $erros++; Write-Output "$($x.Nome): $([IO.File]::ReadAllText("$($x.Saida).txt"))"; continue }
	$destino = "$pasta\$($x.Nome).spv"
	$igual = (Test-Path $destino) -and ((Get-FileHash $destino).Hash -eq (Get-FileHash $x.Saida).Hash)
	if ($Conferir) { if (-not $igual) { $erros++; Write-Output "$($x.Nome).spv esta diferente do .glsl" } }
	elseif (-not $igual) { Copy-Item $x.Saida $destino -Force }
}
Remove-Item -Recurse -Force $obra
Write-Output "$($lista.Count) shaders, $erros com problema"
exit $erros
