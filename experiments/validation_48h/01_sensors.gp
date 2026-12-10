reset
load 'common.gp'
set output 'plots/01_sensors.png'
set multiplot layout 2,2 title 'TErraBuddy — Mediciones ambientales (50 h)'
set title 'Temperatura'
set ylabel '°C'
set yrange [15:25]
plot D every ::1 using ($2/H):4 with lines ls 1 title 'Temperatura', 16 with lines ls 5 title 'Límite óptimo inferior', 24 with lines ls 5 title 'Límite óptimo superior'
set title 'Humedad ambiental (no puntuada)'
set ylabel '% HR'
set yrange [45:80]
plot D every ::1 using ($2/H):5 with lines ls 2 notitle
set title 'Humedad del sustrato'
set ylabel 'Índice relativo (%)'
set yrange [40:80]
plot D every ::1 using ($2/H):6 with steps ls 3 title 'Humedad', 45 with lines ls 5 title 'Límite óptimo inferior', 75 with lines ls 5 title 'Límite óptimo superior'
set title 'Iluminancia instantánea'
set ylabel 'lux'
set yrange [0:150]
plot D every ::1 using ($2/H):7 with lines ls 4 notitle
unset multiplot
unset output
