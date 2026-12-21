$ErrorActionPreference = "Continue"
$PYRO  = "/mnt/d/download/pyro-master/pyro-cpp/pyro"
$SCALE = "D:\project\CudaRuntime1\pyro_compare\scaling"
$LOG   = "D:\project\Fd\Project1\logs\pyro_scaling.log"
$CSV   = "$SCALE\results_pyro.csv"
$TIMEOUT = 2000
$BUDGET_MB = 32000
Add-Content $LOG "== pyro manual-resume (nc_60 onwards) $(Get-Date -Format 'MM-dd HH:mm:ss') =="
function Run-Curve($curve, $names) {
  foreach ($name in $names) {
    $wpath = if ($curve -eq "col") { "/mnt/d/download/pyro_run/col_scaling/$name.csv" } else { "/mnt/d/download/pyro_run/row_scaling/$name.csv" }
    $wout  = "/mnt/d/project/CudaRuntime1/pyro_compare/scaling/pyro_tmp_$name.out"
    $winout = "$SCALE\pyro_tmp_$name.out"
    $trial = 0; $exit = -99; $wall = 0
    while ($trial -lt 2 -and $exit -eq -99) {
      $trial++
      $t0 = Get-Date
      Add-Content $LOG "== pyro $curve $name start(t$trial) $(Get-Date -Format 'HH:mm:ss') =="
      $cmd = "timeout $TIMEOUT $PYRO --input '$wpath' --max-fd-error 0.01 --no-keys --no-header --seed 1 --memory-budget-mb $BUDGET_MB > '$wout' 2>&1"
      & wsl.exe -e bash -c $cmd | Out-Null
      $exit = $LASTEXITCODE
      $t1 = Get-Date
      $wall = [math]::Round(($t1-$t0).TotalSeconds,1)
      if ($exit -eq "-1" -or ($exit -eq "0" -and $wall -lt 2)) { $exit = -99; Start-Sleep -Seconds 10 }
    }
    if ($exit -eq "124") {
      Add-Content $LOG "== pyro $curve $name TIMEOUT(${TIMEOUT}s) wall=${wall}s -> ABORT_CURVE =="
      Add-Content $CSV "$curve,$name,TIMEOUT,$wall"
      return
    } else {
      $afd = 0
      if (Test-Path $winout) { $afd = (Select-String -Path $winout -Pattern 'AFD:' -AllMatches | Measure-Object).Count }
      Add-Content $LOG "== pyro $curve $name DONE wall=${wall}s afd=$afd exit=$exit =="
      Add-Content $CSV "$curve,$name,$afd,$wall"
      if (Test-Path $winout) { Copy-Item -Force $winout "$SCALE\$curve\pyro_$name.out" }
    }
  }
}
# 只跑剩余点 (nc_20~55 已完成)
Run-Curve "col" @("nc_60","nc_65")
Run-Curve "col" @("col_20","col_25","col_30","col_35","col_40","col_45","col_50","col_55","col_60","col_65","col_70","col_75","col_80","col_85","col_90","col_95","col_100")
Run-Curve "row" @("nc_col_50_row100000","nc_col_50_row200000","nc_col_50_row300000","nc_col_50_row400000","nc_col_50_row500000","nc_col_50_row600000","nc_col_50_row700000","nc_col_50_row800000","nc_col_50_row900000","nc_col_50_row1000000")
Run-Curve "row" @("ss_col80row_100000","ss_col80row_200000","ss_col80row_300000","ss_col80row_400000","ss_col80row_500000","ss_col80row_600000","ss_col80row_700000","ss_col80row_800000","ss_col80row_900000","ss_col80row_1000000")
Add-Content $LOG "== pyro ALL DONE $(Get-Date -Format 'MM-dd HH:mm:ss') =="
