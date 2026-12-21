$ErrorActionPreference = "Continue"
$PYRO  = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$INP   = "/mnt/d/download/pyro_run/ground_truth/diabetic_30c_encode.csv"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOGDIR = "D:\project\Fd\Project1\logs"
$LOG   = Join-Path $LOGDIR "alpha_pyro.log"
$CSV   = "$SCALE\diabetic_30c_alpha_pyro.csv"
$alphas = @("0.001","0.005","0.01","0.02","0.03","0.05","0.1","0.2")
"alpha,wall,afd,error_calculations" | Out-File -Encoding ascii $CSV
Add-Content $LOG "== alpha-pyro start $(Get-Date -Format 'MM-dd HH:mm:ss') =="
foreach ($a in $alphas) {
  $wout = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_d30c_a$a.out"
  $winout = "$SCALE\pyro_d30c_a$a.out"
  $t0 = Get-Date
  Add-Content $LOG "== alpha=$a start $(Get-Date -Format 'HH:mm:ss') =="
  $cmd = "timeout 2000 $PYRO --input '$INP' --max-fd-error $a --no-keys --no-header --seed 1 --memory-budget-mb 32000 --report > '$wout' 2>&1"
  & wsl.exe -e bash -c $cmd | Out-Null
  $exit = $LASTEXITCODE
  $t1 = Get-Date
  $wall = [math]::Round(($t1-$t0).TotalSeconds,1)
  if ($exit -eq "124") {
    Add-Content $LOG "== alpha=$a TIMEOUT wall=${wall}s =="
    Add-Content $CSV "$a,TIMEOUT,?,?"
  } else {
    $afd = 0; $ec = "?"
    if (Test-Path $winout) {
      $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count
      $m = Select-String -Path $winout -Pattern 'Error calculations:\s+(\d+)'
      if ($m) { $ec = $m.Matches[0].Groups[1].Value }
    }
    Add-Content $LOG "== alpha=$a DONE wall=${wall}s afd=$afd errcalc=$ec =="
    Add-Content $CSV "$a,$wall,$afd,$ec"
  }
}
Add-Content $LOG "== alpha-pyro ALL DONE $(Get-Date -Format 'HH:mm:ss') =="
