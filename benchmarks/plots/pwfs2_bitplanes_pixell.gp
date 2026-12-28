# Run gnuplot pwfs2_bitplanes_pixell.gp from benchmarks/plots.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
data = "pwfs2_bitplanes_pixell.csv"
array codec[4] = ["Zstd", "LZ4", "zlib", "Adaptive zlib"]
array ink[4] = ["#8049AF", "#C83D38", "#BD6400", "#008568"]
array mark[4] = [7,5,9,6]
array total[4]
dark = "#182B40"
muted = "#516579"
line = "#C9D5DF"
stats data using ($1==$0 && $2==54001800 && $3>0 && $4>0 && $5>0 && $6>0 ? 1 : 0) nooutput
if (STATS_records!=16 || STATS_min!=1) { exit error "Expected PWFS2 planes 0 through 15 in order" }
do for [i=1:4] {
    stats data using (column(i+2)) nooutput
    total[i] = STATS_sum
}

stats data using ($1>=6 && $1<=8 ? $3-$5 : 0) nooutput
middle = STATS_sum

set term pdfcairo size 13in,8.4in font "Lato,14" noenhanced
set output "pwfs2_bitplanes_pixell.pdf"
set multiplot
unset key
set border 3 lc rgb line
set tics nomirror scale 0 tc rgb muted font "Lato,12"
set grid ytics back lc rgb "#DFE6ED"
set ylabel "Payload / plane size" tc rgb dark
set lmargin at screen 0.087
set rmargin at screen 0.505
set tmargin at screen 0.780
set bmargin at screen 0.492
set label 1 "PWFS2   /   Compression by bit plane" at screen 0.04,0.942 font "Lato Bold,27" tc rgb dark
set label 2 "120 × 120 × 30,000    /    INT16    /    PIXELL + BITPACK    /    Each plane compressed independently" at screen 0.041,0.884 tc rgb muted
set arrow 1 from screen 0.04,0.850 to screen 0.965,0.850 nohead lc rgb line
if (total[1]>total[3] && middle>0) {
    set label 9 sprintf("Planes 6–8 account for %.1f%% of zlib’s savings over Zstd",100.*middle/(total[1]-total[3])) at screen 0.965,0.936 right font "Lato Bold,16" tc rgb ink[4]
}
set label 3 "Planes 0–9" at screen 0.087,0.811 font "Lato Bold,16" tc rgb dark
set label 4 "Compressed size as a percentage of one plane" at screen 0.551,0.811 font "Lato Bold,16" tc rgb dark
set label 5 "Plane" at screen 0.551,0.759 font "Lato Bold,13" tc rgb muted
set arrow 2 from screen 0.55,0.737 to screen 0.965,0.737 nohead lc rgb line
set arrow 3 from screen 0.55,0.145 to screen 0.965,0.145 nohead lc rgb line
set label 6 "MB" at screen 0.551,0.115 tc rgb dark font "Lato Bold,13"
set label 7 "Plane 0 holds the sign. Each plane includes padding and occupies 54,001,800 bytes before compression." at screen 0.041,0.047 tc rgb muted font "Lato,12.5"
set label 8 "MB = sum of compressed planes, in decimal megabytes." at screen 0.965,0.047 right tc rgb muted font "Lato,12.5"
xpos(i) = 0.656 + (i-1)*0.102
ypos(j) = 0.713-j*0.036
do for [i=1:4] {
    set label (200+i) "" at screen xpos(i)-(i==4 ? 0.065 : 0.035),0.759 point pt mark[i] ps 0.95 lc rgb ink[i] front
    set label (10+i) codec[i] at screen xpos(i),0.759 right tc rgb ink[i] font "Lato Bold,13"
    set label (20+i) sprintf("%.3f",total[i]/1e6) at screen xpos(i),0.115 right tc rgb dark font "Lato Bold,13"
}
do for [j=0:15] {
    set label (30+j) sprintf("%d",j) at screen 0.576,ypos(j) right tc rgb muted font "Lato,13"
    do for [i=1:4] {
        stats data using ($1==j ? 100.*column(i+2)/$2 : 1/0) nooutput
        set label (100+4*j+i) sprintf("%.4f",STATS_min) at screen xpos(i),ypos(j) right tc rgb dark font "Lato,13"
    }
}
set xrange [-0.25:9.25]
set yrange [0:108]
set xtics 0,1,9
set ytics ("0%%" 0,"25%%" 25,"50%%" 50,"75%%" 75,"100%%" 100)
set object 1 rectangle from first 5.6,graph 0 to first 8.4,graph 1 fc rgb "#EDF6F4" fs solid noborder behind
plot for [i=1:4] data using 1:(100.*column(i+2)/$2) every ::0::9 with linespoints pt mark[i] ps (i==4 ? 1.55 : 0.95) lw 2 lc rgb ink[i]

unset label
unset arrow
unset object
set tmargin at screen 0.359
set bmargin at screen 0.112
set label 1 "Planes 9–15    /    Log scale" at screen 0.087,0.396 font "Lato Bold,16" tc rgb dark
set xrange [8.8:15.2]
set xtics 9,1,15
set logscale y
set yrange [0.001:10]
set ytics ("0.001%%" 0.001,"0.01%%" 0.01,"0.1%%" 0.1,"1%%" 1,"10%%" 10)
plot for [i=1:4] data using 1:(100.*column(i+2)/$2) every ::9::15 with linespoints pt mark[i] ps (i==4 ? 1.55 : 0.95) lw 2 lc rgb ink[i]
unset multiplot
set output
