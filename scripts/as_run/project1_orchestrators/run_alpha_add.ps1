$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$GT    = "D:\project\CudaRuntime1\pyro_compare\ground_truth"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "alpha_add.log"
$CSV   = "$ALPHA\diabetic_30c_alpha_add.csv"
$alphas = @("0.003")
$map = @{ "0.002"="d30c_a002"; "0.003"="d30c_a003"; "0.004"="d30c_a004" }
Add-Content $LOG "== alpha-add start (GT gen + ours x5 + pyro) $(Get-Date -Format 'HH:mm:ss') =="
# 等待 fixed-sample 实验完成 (避免 Stop-Process 冲突)
Add-Content $LOG "== waiting fixed-sample ALL DONE ="
$dlw = (Get-Date).AddHours(8)
while ((Get-Date) -lt $dlw) {
  if (Test-Path "$LOGDIR\fixed_sample.log") { if (Select-String -Path "$LOGDIR\fixed_sample.log" -Pattern 'ALL DONE' -Quiet -ErrorAction SilentlyContinue) { break } }
  Start-Sleep -Seconds 30
}
Add-Content $LOG "== fixed-sample done, starting alpha-add $(Get-Date -Format 'HH:mm:ss') =="

foreach ($a in $alphas) {
  $df = $map[$a]
  # ---- 1) 生成 GT (16/16) ----
  $STATS = "$ALPHA\diabetic_30c_stati${a}_default.txt"
  $JSON  = "$ALPHA\diabetic_30c_ours${a}_default.json"
  $out = Join-Path $LOGDIR "add_gt_$a.stdout.log"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
  Start-Process -FilePath $EXE -ArgumentList "diabetic_30c diabetic_30c_encode 0 $a 16 16" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
  $ok=$false; $dl=(Get-Date).AddSeconds(2400)
  while ((Get-Date) -lt $dl) { if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok=$true; break } }; Start-Sleep -Milliseconds 300 }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  if (-not $ok) { Add-Content $LOG "== $a GT TIMEOUT"; continue }
  Copy-Item -Force $JSON "$GT\diabetic_30c_ours${a}.json"
  $gtcnt = & python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(sum(len(e.get('rhs',[])) for e in d))" "$GT\diabetic_30c_ours${a}.json" 2>$null
  if (-not $gtcnt) { $gtcnt = 0 }
  Copy-Item -Force $JSON "$GT\${df}_ours.json"
  Add-Content $LOG "== $a GT DONE count=$gtcnt =="

  # ---- 2) 我们算法 14/13 x5 ----
  for ($i=1; $i -le 5; $i++) {
    $STATS2 = "$ALPHA\${df}_stati${a}_default.txt"
    $JSON2  = "$ALPHA\${df}_ours${a}_default.json"
    $out2 = Join-Path $LOGDIR "add_ours_${a}_r$i.stdout.log"
    Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
    Remove-Item -Force $STATS2,$JSON2,$out2 -ErrorAction SilentlyContinue
    $t0 = Get-Date
    Start-Process -FilePath $EXE -ArgumentList "$df diabetic_30c_encode 0 $a 13 14" -WorkingDirectory $WD -RedirectStandardOutput $out2 -ErrorAction SilentlyContinue | Out-Null
    $ok=$false; $dl=(Get-Date).AddSeconds(1800)
    while ((Get-Date) -lt $dl) { if (Test-Path $STATS2) { if (Select-String -Path $STATS2 -Pattern 'whole:' -Quiet -ErrorAction SilentlyContinue) { $ok=$true; break } }; Start-Sleep -Milliseconds 300 }
    Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
    if ($ok) {
      $b = Get-Content -Raw $STATS2
      $tt  = if ($b -match 'total_time:([0-9.]+)') { $matches[1] } else { "?" }
      $wh  = if ($b -match 'whole:(\d+)') { $matches[1] } else { "?" }
      $end=(Get-Item $STATS2).LastWriteTime; $st=(Get-Item $out2).CreationTime
      $wall = [math]::Round(($end-$st).TotalSeconds,2)
      $inc  = if ($wh -match '^\d+$') { $gtcnt - [int]$wh } else { "?" }
      Add-Content $LOG "== $a ours r$i wall=${wall}s total=$tt whole=$wh inc=$inc =="
    } else { Add-Content $LOG "== $a ours r$i TIMEOUT" }
  }
}
Add-Content $LOG "== alpha-add ours+GT ALL DONE $(Get-Date -Format 'HH:mm:ss') =="

# ---- 3) pyro (每个 alpha) ----
$PYRO = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$INP  = "/mnt/d/download/pyro_run/ground_truth/diabetic_30c_encode.csv"
foreach ($a in $alphas) {
  $wout = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_d30c_a$a.out"
  $winout = "$SCALE\pyro_d30c_a$a.out"
  $t0 = Get-Date
  Add-Content $LOG "== $a pyro start $(Get-Date -Format 'HH:mm:ss') =="
  $cmd = "timeout 2000 $PYRO --input '$INP' --max-fd-error $a --no-keys --no-header --seed 1 --memory-budget-mb 32000 --report > '$wout' 2>&1"
  & wsl.exe -e bash -c $cmd | Out-Null
  $exit = $LASTEXITCODE
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds,1)
  if ($exit -eq "124") { Add-Content $LOG "== $a pyro TIMEOUT wall=${wall}s"; continue }
  $afd = 0
  if (Test-Path $winout) { $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count }
  Add-Content $LOG "== $a pyro DONE wall=${wall}s afd=$afd =="
}
Add-Content $LOG "== alpha-add ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
