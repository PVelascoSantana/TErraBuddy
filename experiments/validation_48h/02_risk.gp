reset
load 'common.gp'
set output 'plots/02_risk.png'
set multiplot layout 2,1 title 'GPSAM — Riesgos instantáneos'
set ylabel 'Puntuación (0–100)'
set yrange [-3:105]
set title 'Experimento completo (luz inferior no cuantificada)'
plot D every ::1 using ($2/H):($13>=0?$13:1/0) with lines ls 1 title 'Temperatura', D every ::1 using ($2/H):($19>=0?$19:1/0) with lines ls 3 title 'Sustrato', 20 with lines ls 5 title 'Entrada en estado adverso', 80 with lines ls 6 title 'Riesgo crítico'
set xrange [39.4:39.8]
set yrange [-0.2:3]
set title 'Detalle del episodio frío leve'
set ylabel 'Puntuación'
plot D every ::1 using ($2/H):13 with linespoints ls 1 pt 7 ps 0.6 title 'Riesgo registrado', D every ::1 using ($2/H):(floor(20*($4<16?16-$4:0)+0.5)) with points ls 3 pt 6 ps 1.2 title 'Recálculo a partir de temperatura'
unset multiplot
unset output
