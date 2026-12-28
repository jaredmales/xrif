# Run gnuplot sweep.gp from experiments/kpack. The Rice rows come from the original full-cube comparisons.
set encoding utf8
set datafile separator comma
set datafile columnheaders
minval(x,y) = x<y ? x : y
maxval(x,y) = x>y ? x : y
array cubes[3] = ["pwfs1", "pwfs2", "science"]
array titles[3] = ["PWFS1", "PWFS2", "Science"]
array bytes[3]
array rice[3]
do for [i=1:3] {
    stats "../../benchmarks/plots/".cubes[i]."_rice.csv" using (strcol(1) eq "stock-rice" ? (size=$5, 100.0*$6/$5) : 1/0) nooutput
    if (!exists("STATS_records") || STATS_records != 1) { exit error "Missing or duplicate Rice reference" }
    bytes[i] = size
    rice[i] = STATS_min
    if (rice[i] < 44 || rice[i] > 103) { exit error "Adjust Rice range" }
    do for [layout in "uniform split aligned"] {
        do for [k=1:8] {
            stats "results.csv" using ($4 == bytes[i] && strcol(5) eq layout && $6 == k ? (zsize=$10,$9) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records != 1) { exit error "Expected one result per cube, width and layout" }
            if (100*minval(STATS_min,zsize)/bytes[i] < 44 || 100*maxval(STATS_max,zsize)/bytes[i] > 103) { exit error "Adjust plot range" }
        }
    }
}
ink = "#182B40"
muted = "#516579"
green = "#00795F"
red = "#C94A35"
violet = "#8049AF"
blue = "#1858AC"
set term pdfcairo size 13in,8.4in font "Lato,13" noenhanced
set output "sweep.pdf"
set multiplot
unset key
set border 3 lc rgb "#91A3B3" lw 0.8
set tics out nomirror scale 0.4 tc rgb muted
set xtics 1
set ytics 10
set xrange [0.7:8.3]
set yrange [44:103]
set format y "%.0f%%"
set grid ytics back lc rgb "#DDE5EB"
set label 1 "Packing width and compressed size" at screen 0.046,0.943 font "Lato Bold,27" tc rgb ink
set label 2 "16-bit samples    /    Previous-frame differences for packing, adjacent pixels for Rice    /    Payload as a percentage of raw bytes" at screen 0.047,0.892 tc rgb muted font "Lato,14"
set label 3 "Lower is better" at screen 0.956,0.940 right font "Lato Bold,16" tc rgb ink
array labels[4] = ["Uniform planes","Dense split","Byte-aligned split","Stock Rice"]
array colors[4] = [green,red,violet,blue]
array symbols[4] = [7,5,9,0]
do for [j=1:4] {
    x = 0.074 + (j-1)*0.227
    dash = j==4 ? 2 : 1
    set arrow (10+j) from screen x,0.832 to screen x+0.042,0.832 nohead lw 2.3 dt dash lc rgb colors[j]
    if (j<4) { set label (20+j) "" at screen x+0.021,0.832 point pt symbols[j] ps 1.1 lc rgb colors[j] front }
    set label (30+j) labels[j] at screen x+0.053,0.832 font "Lato Bold,13" tc rgb colors[j]
}
set label 40 "LZ4" at screen 0.029,0.574 center rotate by 90 tc rgb ink font "Lato Bold,16"
set label 41 "Zstd" at screen 0.029,0.242 center rotate by 90 tc rgb ink font "Lato Bold,16"
set label 42 "Packing width k (bits)" at screen 0.52,0.035 center tc rgb ink font "Lato Bold,14"
do for [i=1:3] {
    set label (50+i) titles[i] at screen 0.217+(i-1)*0.302,0.758 center tc rgb ink font "Lato Bold,18"
}
do for [row=0:1] {
    do for [i=1:3] {
        left = 0.089+(i-1)*0.302
        set lmargin at screen left
        set rmargin at screen left+0.257
        set tmargin at screen 0.711-row*0.333
        set bmargin at screen 0.436-row*0.333
        plot rice[i] lw 1.8 dt 2 lc rgb blue, \
            for [j=3:1:-1] "results.csv" using ($4 == bytes[i] && strcol(5) eq word("uniform split aligned",j) ? $6 : 1/0):(100.0*column(9+row)/$4) with linespoints pt symbols[j] ps 1 lw 2.2 lc rgb colors[j]
        if (row==0 && i==1) {
            unset label
            unset arrow
        }
    }
}
unset multiplot
set output
