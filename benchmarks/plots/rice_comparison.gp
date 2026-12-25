# Shared layout. Run gnuplot on a per-cube *_rice.gp file from benchmarks/plots.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
data = cube."_rice.csv"
raw_bytes = 2 * width * height * frames

# Read by case name, so row order does not determine the reference or labels.
cases = "stock-rice-adjacent-1 optimized-rice-adjacent-1 blosc2-shuffle-1"
do for [codec in "lz4 zstd zlib"] {
    do for [mode in "bytepack-1 renibble-1 bitpack-1 bitpack-4 none-1"] {
        cases = cases." ".codec."-".mode
    }
}
N = words(cases)
array time_ns[N]
array fraction[N]
array label[N]
array marker[N]
array ink[N]
array detail_size[N]
blue = "#1858AC"
teal = "#008568"
red = "#C83D38"
violet = "#8049AF"
orange = "#BD6400"
dark = "#182B40"
muted = "#516579"
array colors[3] = [red, violet, orange]
# LZ4, Zstd and zlib. Smaller symbols separate close points on PWFS2.
array sizes[3] = [1.05, 1.05, 1.05]
if (cube eq "pwfs2") {
    sizes[2] = 0.85
    sizes[3] = 0.50
}
array methods[5] = ["Bytepack", "Renibble", "Bitpack", "Bitpack  ·  4 workers", "No transforms"]
array symbols[5] = [5, 7, 9, 11, 2]
key(s,m,w) = sprintf("%s-%s-%d",s,m,w)
stats data using (strcol(4) eq fingerprint && $5 == raw_bytes ? 1 : 0) nooutput
if (STATS_records != N || STATS_min != 1) { exit error "Expected 18 cases on the ".cube." cube" }
do for [i=1:N] {
    ratio = -1
    stats data using (key(strcol(1),strcol(2),$3) eq word(cases,i) ? (ratio = $6/$5, $7) : 1/0) nooutput
    if (!exists("STATS_records") || STATS_records != 1 || STATS_min <= 0 || ratio <= 0) {
        exit error "Missing, invalid or duplicate case ".word(cases,i)
    }
    time_ns[i] = STATS_min
    fraction[i] = ratio
    if (i>3) {
        group = int((i-4)/5)+1
        method = (i-4)%5+1
        label[i] = methods[method]
        marker[i] = symbols[method]
        ink[i] = colors[group]
        detail_size[i] = sizes[group]
    } else {
        detail_size[i] = 1.65
    }
}
label[1] = "Stock Rice"
label[2] = "Optimized Rice"
label[3] = "Blosc2 · Zstd 9, shuffle"
marker[1] = 12
marker[2] = 13
marker[3] = 15
ink[1] = blue
ink[2] = blue
ink[3] = teal
t0 = time_ns[1]
if (fraction[1] != fraction[2]) { exit error "Rice payload sizes differ" }

# Only Rice and transformed XRIF cases belong in the lower panel.
in_detail(i) = i<=2 || (i>3 && (i-4)%5 != 4)

# Avoid silently clipping a measured point if the input table changes.
do for [i=1:N] {
    x = time_ns[i]/t0
    y = fraction[i]
    if (x <= 0.045 || x >= 85 || y <= overview_min || y >= 1.06) {
        exit error "Expand overview for ".word(cases,i)
    }
    if (in_detail(i)) {
        if (x <= detail_left || x >= detail_right || y <= detail_min || y >= detail_max) {
            exit error "Expand detail view for ".word(cases,i)
        }
    }
}

set term pdfcairo size 12in,8.7in font "Lato,14" noenhanced
set output cube."_rice.pdf"
set multiplot
unset key
set lmargin at screen 0.083
set rmargin at screen 0.623
set border 3 lc rgb "#8FA1B2" lw 0.8
set tics out nomirror scale 0.4 tc rgb muted font "Lato,12.5"
set grid xtics ytics back lw 0.5 dt solid lc rgb "#DCE3EC"
set logscale x
set format y "%.2f"
set ylabel "Payload bytes / raw bytes" textcolor rgb dark offset 0.3,0
set label 1 caption at screen 0.039,0.951 font "Lato Bold,29" tc rgb dark
set label 2 sprintf("%d × %d × %d pixels    /    INT16    /    Median of six encodes",width,height,frames) at screen 0.040,0.906 font "Lato,14" tc rgb muted
set label 3 sprintf("Optimized Rice encodes %.2f× as fast as stock Rice",t0/time_ns[2]) at screen 0.965,0.949 right tc rgb blue font "Lato Bold,17"
set label 4 sprintf("%.2f ms vs %.2f ms    ·    Identical payloads",time_ns[2]/1e6,t0/1e6) at screen 0.965,0.906 right tc rgb muted
set arrow 1 from screen 0.04,0.879 to screen 0.965,0.879 nohead lc rgb "#BCCAD7"

# Group the marker key by codec and show the two plotted coordinates for each point.
left = 0.665
tx = 0.883
fy = 0.965
set label 5 "Case" at screen left,0.839 tc rgb muted font "Lato Bold,14"
set label 6 "Time" at screen tx,0.839 right tc rgb muted font "Lato Bold,14"
set label 7 "Fraction" at screen fy,0.839 right tc rgb muted font "Lato Bold,14"
set arrow 2 from screen left,0.818 to screen fy,0.818 nohead lc rgb "#BCCAD7"
do for [i=1:N] {
    section = int((i+1)/5)
    row = 0.792 - (i-1)*0.0325 - section*0.050
    if (i==4 || i==9 || i==14) {
        set label (100+i) word("XRIF/LZ4 XRIF/Zstd XRIF/zlib", section) at screen left,row+0.035 tc rgb ink[i] font "Lato Bold,14"
    }
    set label (200+i) "" at screen left+0.007,row point pt marker[i] ps 1.2 lc rgb ink[i] front
    set label (300+i) label[i] at screen left+0.022,row tc rgb dark font "Lato,13.5"
    set label (400+i) sprintf("%.3f×",time_ns[i]/t0) at screen tx,row right tc rgb dark font "Lato,13.5"
    set label (500+i) sprintf("%.4f",fraction[i]) at screen fy,row right tc rgb dark font "Lato,13.5"
}
set label 8 "One worker unless marked. Packed XRIF cases use" at screen left,0.055 tc rgb muted font "Lato,12.5"
set label 9 "previous-frame differences. Lower is better on both axes." at screen left,0.032 tc rgb muted font "Lato,12.5"

# Full range and a detail view of the packed cases. The dashed line is stock Rice.
set tmargin at screen 0.800
set bmargin at screen 0.510
set label 10 "All 18 cases" at screen 0.083,0.839 font "Lato Bold,17" tc rgb dark
set arrow 3 from first 1, graph 0 to first 1, graph 1 nohead dt (5,4) lc rgb blue lw 1.2 back
set xrange [0.045:85]
set yrange [overview_min:1.06]
set ytics 0.1
set xtics ("0.05×" 0.05,"0.1×" 0.1,"0.2×" 0.2,"0.5×" 0.5,"1×" 1,"2×" 2,"5×" 5,"10×" 10,"20×" 20,"50×" 50)
set label 11 "Stock Rice  ·  1×" at first 1.13,1.025 tc rgb blue font "Lato Bold,13"
set label 12 "Blosc2" at first time_ns[3]/t0, fraction[3]+0.064 center tc rgb teal font "Lato Bold,13"
if (cube eq "pwfs1") {
    # The two untransformed markers nearly coincide on PWFS1.
    set label 13 "Zstd and LZ4" at first 0.083,1.003 tc rgb muted font "Lato,12.5"
} else {
    set label 13 "LZ4" at first time_ns[8]/t0*1.13, fraction[8] tc rgb muted font "Lato,12.5"
    set label 15 "Zstd" at first time_ns[13]/t0*1.13, fraction[13] tc rgb muted font "Lato,12.5"
}
set label 14 "zlib" at first time_ns[18]/t0*1.13,fraction[18] tc rgb muted font "Lato,12.5"
plot for [i=N:1:-1] '+' using (time_ns[i]/t0):(fraction[i]) every ::0::0 with points pt marker[i] ps (i<=2 ? 1.25 : 0.9) lw 1.3 lc rgb ink[i]

unset label
unset arrow 1
unset arrow 2
set tmargin at screen 0.382
set bmargin at screen 0.101
set label 20 "Packed XRIF and Rice  ·  Detail" at screen 0.083,0.430 font "Lato Bold,17" tc rgb dark
set xrange [detail_left:detail_right]
set yrange [detail_min:detail_max]
set ytics 0.02
set xtics ("0.15×" 0.15,"0.2×" 0.2,"0.3×" 0.3,"0.5×" 0.5,"0.7×" 0.7,"1×" 1,"1.5×" 1.5,"2×" 2)
if (detail_left < 0.1) { set xtics add ("0.1×" 0.1) }
set xlabel "Encode time relative to stock Rice (log scale)" tc rgb dark offset 0,-0.3
set arrow 4 from first time_ns[2]/t0,fraction[2] to first 1,fraction[1] nohead lw 1.2 lc rgb blue back
set label 21 sprintf("Optimized Rice  ·  %.3f×",time_ns[2]/t0) at first time_ns[2]/t0,fraction[2]-0.014 center tc rgb blue font "Lato Bold,13"
set label 22 "Stock Rice" at first 0.965,fraction[1]-0.014 right tc rgb blue font "Lato Bold,13"
plot for [i=N:1:-1] '+' using (time_ns[i]/t0):(in_detail(i) ? fraction[i] : 1/0) every ::0::0 with points pt marker[i] ps detail_size[i] lw 1.5 lc rgb ink[i]
unset multiplot
set output
