$ErrorActionPreference = "Continue"
$ALPHA  = "D:\project\CudaRuntime1\pyro_compare\alpha"
$EXE    = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD     = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$STATS  = Join-Path $ALPHA "ss_join_i_hd_cd_t_d_stati0.01_default.txt"
$JSON   = Join-Path $ALPHA "ss_join_i_hd_cd_t_d_ours0.01_default.json"
$OUTLOG = Join-Path $LOGDIR "ssjoin_sig_rerun.log"
# 等待主编排(2,3,4,9,13,15,16)完成: 日志出现 ALL DONE 且无 Project1
Add-Content $OUTLOG "== sig14-followup waiting for batch done =="
$deadline = (Get-Date).AddHours(3)
while ((Get-Date) -lt $deadline) {
  $batchDone = $false
  if (Test-Path $OUTLOG) { if (Select-String -Path $OUTLOG -Pattern 'ALL DONE' -Quiet -ErrorAction SilentlyContinue) { $batchDone = $true } }
  if ($batchDone -and -not (Get-Process Project1 -ErrorAction SilentlyContinue)) { break }
  Start-Sleep -Seconds 10
}
Add-Content $OUTLOG "== sig14-followup start $(Get-Date -Format 'MM-dd HH:mm:ss') =="
$sig = 14
Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
Remove-Item -Force $STATS,$JSON -ErrorAction SilentlyContinue
$out = Join-Path $LOGDIR "ssjoin_sig$sig.stdout.log"
$err = Join-Path $LOGDIR "ssjoin_sig$sig.stderr.log"
Remove-Item -Force $out,$err -ErrorAction SilentlyContinue
$t0 = Get-Date
Start-Process -FilePath $EXE -ArgumentList "ss_join_i_hd_cd_t_d ss_join_i_hd_cd_t_d_encode 0 0.01 14 $sig" -WorkingDirectory $WD -RedirectStandardOutput $out -RedirectStandardError $err | Out-Null
$ok = $false
$deadline2 = (Get-Date).AddSeconds(3900)
while ((Get-Date) -lt $deadline2) {
  if (Test-Path $STATS) {
    if (Select-String -Path $STATS -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break }
  }
  Start-Sleep -Seconds 5
}
Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
$wall = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
if ($ok) {
  Copy-Item -Force $STATS "$ALPHA\ss_join_i_hd_cd_t_d_stati_sig$sig.txt"
  Copy-Item -Force $JSON  "$ALPHA\ss_join_i_hd_cd_t_d_ours_sig$sig.json"
  Add-Content $OUTLOG "== sig=$sig ub=14 done $(Get-Date -Format 'MM-dd HH:mm:ss') wall=${wall}s ok=$ok =="
  Add-Content $OUTLOG (Get-Content -Raw $STATS)
} else {
  Add-Content $OUTLOG "== sig=$sig ub=14 TIMEOUT wall=${wall}s =="
}
Add-Content $OUTLOG "== sig14-followup ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
