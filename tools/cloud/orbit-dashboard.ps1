# Opens the ORBIT dashboard: an SSH tunnel with your server key to 127.0.0.1:8480 on the VPS,
# then the browser. The dashboard is never reachable from the internet; close this window to end it.
$key = "$env:USERPROFILE\.ssh\orbit_vps"
$server = "administrator@81.88.23.210"
Write-Host "ORBIT Dashboard: http://127.0.0.1:8480  (Fenster offen lassen, schliessen = beenden)"
Start-Job { Start-Sleep 3; Start-Process "http://127.0.0.1:8480" } | Out-Null
ssh -i $key -o IdentitiesOnly=yes -o ExitOnForwardFailure=yes -N -L 8480:127.0.0.1:8480 $server
