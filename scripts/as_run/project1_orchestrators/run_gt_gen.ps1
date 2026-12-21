$ErrorActionPreference = "Continue"
$ALPHA = "D:\project\CudaRuntime1\pyro_compare\alpha"
$GT    = "D:\project\CudaRuntime1\pyro_compare\ground_truth"
$EXE   = "D:\project\Fd\Project1\x64\Release\Project1.exe"
$WD    = "D:\project\Fd\Project1\x64\Release"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "gt_gen.log"
$CSV   = "$ALPHA\diabetic_30c_gt_16_16.csv"
$alphas = @("0.001","0.005","0.01","0.02","0.03","0.05","0.1","0.2")
"alpha,gt_singleRHS,wall,note" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== GT generation start (16/16 parallel) $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($a in $alphas) {
  $STATS = "$ALPHA\diabetic_30c_stati${a}_default.txt"
  $JSON  = "$ALPHA\diabetic_30c_ours${a}_default.json"
  $out = Join-Path $LOGDIR "gt_$a.stdout.log"
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  Remove-Item -Force $STATS,$JSON,$out -ErrorAction SilentlyContinue
  $t0 = Get-Date
  Start-Process -FilePath $EXE -ArgumentList "diabetic_30c diabetic_30c_encode 0 $a 16 16" -WorkingDirectory $WD -RedirectStandardOutput $out -ErrorAction SilentlyContinue | Out-Null
  $ok = $false; $deadline = (Get-Date).AddSeconds(3600)
  while ((Get-Date) -lt $deadline) {
    if (Test-Path $STATS) { if (Select-String -Path $STATS -Pattern 'total_time' -Quiet -ErrorAction SilentlyContinue) { $ok = $true; break } }
    Start-Sleep -Milliseconds 300
  }
  Stop-Process -Name Project1 -Force -ErrorAction SilentlyContinue
  $wall = [math]::Round(((Get-Date) - $t0).TotalSeconds, 1)
  if ($ok) {
    # 存 GT: 复制输出 json 到 ground_truth/diabetic_30c_ours<alpha>.json
    $dest = "$GT\diabetic_30c_ours${a}.json"
    Copy-Item -Force $JSON $dest
    # 单RHS计数
    $cnt = (Select-String -Path $JSON -Pattern '":\[' -AllMatches | Measure-Object).Count  # 粗略
    # 用 python 精确计数
    $cnt = & python3 -c "import json,sys;d=json.load(open(sys.argv[1]));print(sum(len(e.get('rhs',[])) for e in d))" $dest 2>$null
    Add-Content $CSV "$a,$cnt,$wall,OK"
    Add-Content $LOG "== GT($a) DONE wall=${wall}s singleRHS=$cnt -> $dest =="
  } else {
    Add-Content $CSV "$a,?,TIMEOUT,?"
    Add-Content $LOG "== GT($a) TIMEOUT =="
  }
}
Add-Content $LOG "== GT ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
