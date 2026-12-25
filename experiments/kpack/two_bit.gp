# Run gnuplot two_bit.gp or gnuplot -e 'optimized=1' two_bit.gp from experiments/kpack.
if (!exists("optimized")) optimized=0
stem = optimized ? "bitpack" : "two_bit"
n = optimized ? 4 : 3
title = optimized ? "Bitpack throughput" : "Two-bit packing throughput"
kernels = optimized ? "Two-bit and fast bitpack use AVX2" : "Two-bit uses AVX2"
set encoding utf8
set datafile separator comma
set datafile columnheaders
array method[4] = ["renibble", "two-bit", "bitpack", "bitpack-fast"]
array names[4] = ["Renibble", "Two-bit", "Bitpack", "Fast bitpack"]
array colors[4] = ["#4470A8", "#008265", "#9D739F", "#C45B1E"]
array rates[3*n]
ink = "#182B40"
muted = "#516579"
set term pdfcairo size 12in,8in font "Lato,13" noenhanced
set output stem.".pdf"
set multiplot
unset key
set border 3 lc rgb "#97ADBE" lw 0.8
set tics out nomirror scale 0.4 tc rgb muted
set grid ytics back lc rgb "#DEE6EF"
set style fill solid 1.0 noborder
set boxwidth 0.81 absolute
set xrange [0.4:3*n+2.6]
set yrange [0:5.5]
set ytics 1
set xtics ("PWFS1" (n+1)*0.5,"PWFS2" (n+1)*1.5,"Science" (n+1)*2.5) scale 0
set label 1 title at screen 0.048,0.938 tc rgb ink font "Lato Bold,26"
set label 2 "Raw GB/s    /    Median of six runs    /    One worker    /    PREVIOUS    /    ".kernels at screen 0.05,0.883 tc rgb muted font "Lato,14"
set label 3 "Higher is better" at screen 0.955,0.883 right tc rgb ink font "Lato Bold,14"
do for [i=1:n] {
    x=optimized ? 0.421+(i-1)*0.137 : 0.555+(i-1)*0.153
    set label (10+i) "" at screen x,0.939 point pt 5 ps 1.5 lc rgb colors[i]
    set label (20+i) names[i] at screen x+0.015,0.939 tc rgb colors[i] font "Lato Bold,15"
}
do for [row=0:1] {
    codec = word("lz4 zstd",row+1)
    do for [col=0:1] {
        left = 0.07 + 0.48*col
        top = 0.758 - 0.389*row
        set lmargin at screen left
        set rmargin at screen left+0.407
        set tmargin at screen top
        set bmargin at screen top-0.291
        set label 4 word("LZ4 Zstd",row+1)."   /   ".word("Encode Decode",col+1) at screen left,top+0.037 tc rgb ink font "Lato Bold,17"
        do for [i=1:3*n] {
            cube = word("pwfs1 pwfs2 science",int((i-1)/n)+1)
            m = (i-1)%n+1
            stats [*:*] [*:*] stem.".csv" using (strcol(1) eq cube && strcol(4) eq codec && strcol(5) eq method[m] ? (raw=$3, column(9+col)) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records!=6 || STATS_min<=0) { exit error "Expected six timings for ".cube." ".codec." ".method[m] }
            rates[i] = raw/STATS_median
            if (rates[i]>5.2) { exit error "Expand the throughput axis" }
            set label (30+i) sprintf("%.2f",rates[i]) at first i+int((i-1)/n),rates[i]+0.19 center tc rgb ink font "Lato Bold,12"
        }
        plot for [i=1:3*n] '+' using (i+int((i-1)/n)):(rates[i]) every ::0::0 with boxes lc rgb colors[(i-1)%n+1]
        unset label
    }
}
unset multiplot
set output
