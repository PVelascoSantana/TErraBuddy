reset
load 'common.gp'
set output 'plots/05_states.png'
set multiplot layout 2,1 title 'GPSAM — Evolución del estado y cobertura'
set title 'Estado consolidado'
set ylabel 'Estado'
set yrange [-0.3:1.3]
set ytics ('HAPPY' 0,'UNKNOWN' 1)
set arrow 1 from 30.275,graph 0 to 30.275,graph 1 nohead dt 2 lc rgb '#a86439'
plot D every ::1 using ($2/H):($35==8?1:($35==0?0:1/0)) with steps ls 1 title 'Estado observado'
set title 'Disponibilidad de historial diario y cobertura'
set ylabel 'Indicador'
set ytics 0,1,1
plot D every ::1 using ($2/H):38 with steps ls 1 title 'Cobertura', D every ::1 using ($2/H):44 with points ls 2 pt 6 ps 0.3 title 'Día anterior válido'
unset multiplot
unset output
