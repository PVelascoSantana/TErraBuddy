reset
load 'common.gp'
set output 'plots/04_light.png'
set multiplot layout 2,1 title 'GPSAM — Exposición lumínica diaria'
set ylabel 'lux·h'
set yrange [0:600]
set title 'Acumulación diaria (reinicio a medianoche UTC)'
plot D every ::1 using ($2/H):41 with lines ls 4 title 'Acumulación parcial', D every ::1 using ($2/H):($44==1?$45:1/0) with lines ls 2 title 'Último día válido'
set title 'Día UTC completo: 8 de diciembre'
set ylabel 'lux·h'
set yrange [0:35000]
unset xlabel
set xrange [-0.5:1.5]
set xtics ('Medido' 0,'Mínimo óptimo' 1)
set boxwidth 0.55
set style fill solid 0.85 border -1
unset key
plot 'data/days.csv' every ::1 using ($3==1?0:1/0):2 with boxes lc rgb '#b38b19', 'data/light_target.csv' every ::1 using 1:2 with boxes lc rgb '#63845b'
unset multiplot
unset output
