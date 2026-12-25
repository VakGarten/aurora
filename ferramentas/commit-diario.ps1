# Commit diario do jogo no GitHub.
#   -Ligar <endereco> [-Hora 21:00]   primeiro envio e agendamento
#   (sem nada)                        faz o commit de hoje, se algo mudou
#   -Desligar                         para de rodar todo dia
param([string]$Ligar, [string]$Hora = '21:00', [switch]$Desligar, [switch]$SemAgendar)
$pasta = Split-Path $PSScriptRoot -Parent
$tarefa = 'Aurora - commit diario'
$registro = Join-Path $pasta '.git\commit-diario.log'

function Write-Log($t) {
	Write-Output $t
	if (Test-Path "$pasta\.git") { Add-Content -Path $registro -Value "$(Get-Date -Format 'yyyy-MM-dd HH:mm')  $t" -Encoding utf8 }
}
function Stop-Aqui($t) { Write-Log "ERRO: $t"; exit 1 }

if ($Desligar) {
	try { Unregister-ScheduledTask -TaskName $tarefa -Confirm:$false -ErrorAction Stop; Write-Output 'Desligado.' } catch { Write-Output 'Ja estava desligado.' }
	exit 0
}
if (-not (Get-Command git -ErrorAction SilentlyContinue)) { Stop-Aqui 'git nao encontrado' }

if ($Ligar) {
	$remoto = git ls-remote --heads $Ligar
	if ($LASTEXITCODE) { Stop-Aqui 'nao consegui abrir o repositorio: confira o endereco e o login' }
	if (-not (Test-Path "$pasta\.git")) {
		if ($remoto) { Stop-Aqui 'o repositorio ja tem conteudo. Use um vazio, para nada ser misturado' }
		git -C $pasta init -q -b main
		git -C $pasta remote add origin $Ligar
		# Endereco anonimo do GitHub: o seu e-mail de verdade nao aparece nos commits.
		if ($Ligar -match 'github\.com[/:]([^/]+)/') {
			$dono = $Matches[1]
			try { $id = (Invoke-RestMethod "https://api.github.com/users/$dono" -UserAgent 'commit-diario').id } catch { Stop-Aqui 'nao consegui ler o usuario no GitHub' }
			git -C $pasta config user.name $dono
			git -C $pasta config user.email "$id+$dono@users.noreply.github.com"
		}
	} else { git -C $pasta remote set-url origin $Ligar }
} else {
	if (-not (Test-Path "$pasta\.git")) { Stop-Aqui 'ainda nao foi ligado: use -Ligar <endereco>' }
	$env:GIT_TERMINAL_PROMPT = '0'      # sozinho, nao abre janela de login
	$env:GCM_INTERACTIVE = 'never'
}

git -C $pasta -c core.safecrlf=false add -A
if ($LASTEXITCODE) { Stop-Aqui 'git add falhou' }
$mudou = @(git -C $pasta -c core.quotepath=false diff --cached --name-only)
$grandes = $mudou | Where-Object { (Test-Path -LiteralPath "$pasta\$_") -and (Get-Item -LiteralPath "$pasta\$_").Length -gt 95MB }
if ($grandes) { Stop-Aqui "arquivo grande demais para o GitHub: $grandes" }
if ($mudou.Count) {
	git -C $pasta commit -q -m "Aurora: $(Get-Date -Format 'yyyy-MM-dd'), $($mudou.Count) arquivo(s)"
	if ($LASTEXITCODE) { Stop-Aqui 'git commit falhou' }
}
git -C $pasta push -q -u origin main
if ($LASTEXITCODE) { Stop-Aqui 'o envio falhou. O commit ficou guardado e vai junto na proxima vez' }
if ($mudou.Count) { Write-Log "enviado: $($mudou.Count) arquivo(s)" } else { Write-Log 'nada mudou hoje: sem commit' }

if ($Ligar -and -not $SemAgendar) {
	$acao = New-ScheduledTaskAction -Execute 'powershell.exe' -Argument "-NoProfile -WindowStyle Hidden -ExecutionPolicy Bypass -File `"$PSCommandPath`""
	$quando = New-ScheduledTaskTrigger -Daily -At $Hora
	$regras = New-ScheduledTaskSettingsSet -StartWhenAvailable -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -ExecutionTimeLimit (New-TimeSpan -Hours 1)
	try { Register-ScheduledTask -TaskName $tarefa -Action $acao -Trigger $quando -Settings $regras -Force -ErrorAction Stop | Out-Null } catch { Stop-Aqui "nao consegui agendar: $_" }
	Write-Log "agendado: todo dia as $Hora"
}
