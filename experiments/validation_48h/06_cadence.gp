reset
load 'common.gp'
set output 'plots/06_cadence.png'
set multiplot layout 2,1 title 'TErraBuddy — Regularidad de adquisición y registro'
set title 'Intervalos entre registros'
set ylabel 'Segundos'
set yrange [59.8:61.4]
plot 'data/cadence.csv' every ::1 using 1:2 with points ls 1 pt 7 ps 0.35 title 'Intervalo real', 60 with lines ls 5 title 'Objetivo (60 s)'
set title 'Edad de las últimas mediciones'
set ylabel 'Segundos'
set yrange [0:320]
plot D every ::1 using ($2/H):($9/1000) with points ls 1 pt 7 ps 0.3 title 'Temperatura', D every ::1 using ($2/H):($12/1000) with points ls 4 pt 6 ps 0.3 title 'Luz', D every ::1 using ($2/H):($11/1000) with points ls 3 pt 7 ps 0.3 title 'Sustrato', 300 with lines ls 5 title 'Periodo del sustrato'
unset multiplot
unset output
