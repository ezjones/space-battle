# Names every other program holding more than $mb MB of graphics memory, which on this PC means it is rendering.
# (The Windows "GPU utilization" counters stay near zero for Vulkan compute on this AMD driver, so they are no use here.)
param([int]$mb = 1200, [string]$allow = '')  # allow: programs it is fine to run beside, separated by commas
$n=@{}; Get-Process | % {$n[[string]$_.Id]=$_.Name}
foreach($x in Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory){ $u=[double]$x.DedicatedUsage/1MB; if($u -lt 700){continue}
  $q=($x.Name -replace '^pid_(\d+)_.*','$1'); $w="$($n[$q])"; if($w -like 'space_battle*' -or $w -in 'dwm','explorer' -or $w -in ($allow -split ',')){continue}; if($u -lt $mb -and $w -notlike 'vmwp*' -and $w -notlike 'vmmem*'){continue};  # vmwp: Linux programs in WSL
  "BUSY $w (pid $q, {0:n1} GB)" -f ($u/1024) }
"CHECKED"
