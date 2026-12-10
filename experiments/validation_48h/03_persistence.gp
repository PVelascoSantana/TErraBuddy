reset
load 'common.gp'
set output 'plots/03_persistence.png'
set multiplot layout 2,1 title 'GPSAM — Persistencia del episodio frío'
set xrange [39.4:39.8]
set title 'Exposición continua fuera del intervalo óptimo'
set ylabel 'Segundos'
set yrange [0:300]
plot D every ::1 using ($2/H):15 with linespoints ls 1 pt 7 ps 0.6 notitle
set title 'Relación exposición / tolerancia (7200 s)'
set ylabel 'Persistencia'
set yrange [0:1.05]
plot D every ::1 using ($2/H):16 with points ls 1 pt 7 ps 1.2 title 'Persistencia conocida', 1 with lines ls 6 title 'Umbral de atención'
unset multiplot
unset output
