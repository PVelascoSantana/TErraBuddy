set terminal pngcairo size 1600,1000 enhanced font 'Sans,17' background rgb '#ffffff'
set encoding utf8
set datafile separator ','
set datafile missing 'nan'
set grid ytics lc rgb '#dce3df'
set border 3 lc rgb '#53635a'
set tics nomirror
set key opaque top right
set xlabel 'Tiempo desde el arranque (h)'
set xrange [0:51]
set style line 1 lc rgb '#345443' lw 2.5
set style line 2 lc rgb '#397da3' lw 2.5
set style line 3 lc rgb '#a86439' lw 2.5
set style line 4 lc rgb '#b38b19' lw 2.5
set style line 5 lc rgb '#8c9990' lw 1.5 dt 2
set style line 6 lc rgb '#a63d40' lw 1.8 dt 2
D='data/experiment.csv'
H=3600000.0
