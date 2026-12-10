reset
load 'common.gp'
set output 'plots/07_trends.png'
set multiplot layout 3,1 title 'GPSAM — Tendencias históricas registradas'
set title 'Temperatura (ventana de hasta 7,5 min)'
set ylabel '°C/h'
set yrange [*:*]
plot D every ::1 using ($2/H):17 with lines ls 1 notitle, 0 with lines ls 5 notitle
set title 'Sustrato (ventana de hasta 75 min)'
set ylabel 'puntos %/h'
set yrange [*:*]
plot D every ::1 using ($2/H):23 with steps ls 3 notitle, 0 with lines ls 5 notitle
set title 'Luz (ventana de hasta 7,5 min)'
set ylabel 'lux/h'
set yrange [*:*]
plot D every ::1 using ($2/H):29 with lines ls 4 notitle, 0 with lines ls 5 notitle
unset multiplot
unset output
