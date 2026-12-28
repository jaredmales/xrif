# Shared layout. Run gnuplot on a per-cube *_rice.gp file from benchmarks/plots.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
# Use gnuplot -e "pixell=1" to select the spatial measurements and a separate output.
spatial = exists("pixell") ? pixell : 0
stem = cube."_rice".(spatial ? "_pixell" : "")
data = stem.".csv"
if (spatial && cube eq "pwfs1") {
    detail_max = 0.690
    detail_right = 2.10
}
raw_bytes = 2 * width * height * frames

# Join measurements by name. Each paired row has one fraction and two timings.
cases = "stock-rice-adjacent-1 xrif-rice-none-1 xrif-rice-none-4"
codecs = "lz4 zstd zlib zlib-adaptive"
do for [codec in codecs] {
    do for [mode in "bytepack-1 bytepack-4 renibble-1 renibble-4 bitpack-1 bitpack-4 none-1"] {
        cases = cases." ".codec."-".mode
    }
}
N = words(cases)
array time_ns[N]
array fraction[N]
array label[N]
array marker[N]
array ink[N]
blue = "#1858AC"
teal = "#008568"
red = "#C83D38"
violet = "#8049AF"
orange = "#BD6400"
dark = "#182B40"
muted = "#516579"
array colors[4] = [red, violet, orange, teal]
array sections[4] = ["XRIF/LZ4", "XRIF/Zstd", "XRIF/zlib", "XRIF/adaptive zlib"]
array methods[4] = ["Bytepack", "Renibble", "Bitpack", "No transforms"]
array symbols[7] = [5, 4, 7, 6, 9, 8, 2]
# Three Rice cases followed by seven measurements per XRIF codec.
control(g) = 3+7*g
group(i) = int((i-4)/7)+1
mode(i) = (i-4)%7+1
paired(i) = i==2 || i==3 || (i>3 && mode(i)<7)
four(i) = i==3 || (i>3 && paired(i) && mode(i)%2==0)
key(s,m,w) = sprintf("%s-%s-%d",s,m,w)
stats data using (strcol(4) eq fingerprint && $5 == raw_bytes ? 1 : 0) nooutput
if (STATS_records != N-3 || STATS_min != 1) { exit error sprintf("Expected %d cases on the %s cube",N-3,cube) }
load "camera_data.gp"
load "rice_data.gp"
c = cube eq "pwfs1" ? 1 : (cube eq "pwfs2" ? 2 : 3)
if (cube ne cube_name(c) || raw_bytes != raw[c] || fingerprint ne fp[c]) { exit error "Wrong Rice input" }
do for [i=1:3] {
    j = 3*(c-1)+i
    time_ns[i] = rice_encode[j]*1e6
    fraction[i] = 1.0*rice_bytes[j]/raw_bytes
    ink[i] = blue
}
do for [i=4:N] {
    ratio = -1
    stats data using (key(strcol(1),strcol(2),$3) eq word(cases,i) ? (ratio = $6/$5, $7) : 1/0) nooutput
    if (!exists("STATS_records") || STATS_records != 1 || STATS_min <= 0 || ratio <= 0) {
        exit error "Missing, invalid or duplicate case ".word(cases,i)
    }
    time_ns[i] = STATS_min
    fraction[i] = ratio
    if (four(i) && fraction[i]!=fraction[i-1]) { exit error "Worker payload sizes differ for ".word(cases,i) }
    label[i] = methods[int((mode(i)-1)/2)+1]
    marker[i] = symbols[mode(i)]
    ink[i] = colors[group(i)]
}
label[1] = "Stock Rice"
label[2] = "XRIF Rice"
marker[2] = 13
marker[3] = 12
t0 = time_ns[1]
# Compare four-worker Bitpack in the two zlib series.
ordinary = time_ns[control(3)-1]
adaptive = time_ns[control(4)-1]
in_detail(i) = i<=3 || paired(i)

# Avoid silently clipping a measured point if the input table changes.
do for [i=1:N] {
    x = time_ns[i]/t0
    y = fraction[i]
    if (x <= 0.05 || x >= 3.5 || y <= overview_min || y >= 1.06) {
        exit error "Expand overview for ".word(cases,i)
    }
    if (in_detail(i) && (x <= detail_left || x >= detail_right || y <= detail_min || y >= detail_max)) {
        exit error "Expand detail view for ".word(cases,i)
    }
}

set term pdfcairo size 13.0in,9.9in font "Lato,14" noenhanced
set output stem.".pdf"
set multiplot
unset key
set lmargin at screen 0.078
set rmargin at screen 0.585
set border 3 lc rgb "#8FA1B2" lw 0.8
set tics out nomirror scale 0.4 tc rgb muted font "Lato,12.5"
set grid xtics ytics back lw 0.5 dt solid lc rgb "#DCE3EC"
set logscale x
set format y "%.2f"
set ylabel "Payload bytes / raw bytes" textcolor rgb dark offset 0.3,0
set label 1 (spatial ? caption."   /   PIXELL" : caption) at screen 0.039,0.951 font "Lato Bold,29" tc rgb dark
set label 2 sprintf("%d × %d × %d pixels    /    INT16    /    Median of six encodes",width,height,frames) at screen 0.040,0.906 font "Lato,14" tc rgb muted
set label 3 sprintf("Bitpack with adaptive zlib    ·    %.2f× speedup",ordinary/adaptive) at screen 0.965,0.949 right tc rgb teal font "Lato Bold,18"
set label 4 sprintf("4 workers each    ·    %.2f ms vs %.2f ms with ordinary zlib",adaptive/1e6,ordinary/1e6) at screen 0.965,0.906 right tc rgb muted
set arrow 1 from screen 0.04,0.879 to screen 0.965,0.879 nohead lc rgb "#BCCAD7"

# One row per method. Filled and open XRIF symbols indicate one and four workers.
left = 0.618
serial = 0.805
parallel = 0.890
fy = 0.965
set label 5 "Case" at screen left,0.839 tc rgb muted font "Lato Bold,14"
set label 6 "1 worker" at screen serial,0.839 right tc rgb muted font "Lato Bold,13"
set label 7 "4 workers" at screen parallel,0.839 right tc rgb muted font "Lato Bold,13"
set label 8 "Fraction" at screen fy,0.839 right tc rgb muted font "Lato Bold,13"
set arrow 2 from screen left,0.818 to screen fy,0.818 nohead lc rgb "#BCCAD7"
k = 0
do for [i=1:N] {
    if (!four(i)) {
        section = (i<=3 ? 0 : group(i))
        row = 0.790 - k*0.029 - section*0.045
        if (i>3 && mode(i)==1) {
            set label (100+i) sections[section] at screen left,row+0.033 tc rgb ink[i] font "Lato Bold,14"
        }
        if (i==1) {
            set label (200+i) "★" at screen left+0.007,row center tc rgb blue font "DejaVu Sans,15" front
        } else {
            set label (200+i) "" at screen left+0.007,row point pt marker[i] ps 1.1 lc rgb ink[i] front
        }
        set label (300+i) label[i] at screen left+0.021,row tc rgb dark font "Lato,13.5"
        set label (400+i) sprintf("%.3f×",time_ns[i]/t0) at screen serial,row right tc rgb dark font "Lato,13.5"
        if (paired(i)) {
            set label (450+i) sprintf("%.3f×",time_ns[i+1]/t0) at screen parallel,row right tc rgb dark font "Lato,13.5"
        } else {
            set label (450+i) "—" at screen parallel,row right tc rgb "#8798A7" font "Lato,13.5"
        }
        set label (500+i) sprintf("%.4f",fraction[i]) at screen fy,row right tc rgb dark font "Lato,13.5"
        k = k+1
    }
}
set label 9 (spatial ? "Packed XRIF uses PIXELL spatial differences." : "Packed XRIF uses previous-frame differences.") at screen left,0.083 tc rgb muted font "Lato,12.5"
set label 16 "Filled marks show 1 worker, open marks show 4." at screen left,0.058 tc rgb muted font "Lato,12.5"
set label 17 "Times are relative to stock Rice. Lower is better." at screen left,0.033 tc rgb muted font "Lato,12.5"

# Overview and expanded view of packed methods. Stock Rice defines 1×.
set tmargin at screen 0.800
set bmargin at screen 0.510
set label 10 sprintf("All %d cases",N) at screen 0.078,0.839 font "Lato Bold,17" tc rgb dark
set arrow 3 from first 1, graph 0 to first 1, graph 1 nohead dt (5,4) lc rgb blue lw 1.2 back
set arrow 4 from first time_ns[2]/t0,fraction[2] to first time_ns[3]/t0,fraction[3] nohead lw 1.2 lc rgb blue back
set xrange [0.05:3.5]
set yrange [overview_min:1.06]
set ytics 0.1
set xtics ("0.05×" 0.05,"0.1×" 0.1,"0.2×" 0.2,"0.5×" 0.5,"1×" 1,"2×" 2,"3×" 3)
set label 11 sprintf("Stock Rice  ·  %.2f ms",t0/1e6) at first 1.08,1.023 tc rgb blue font "Lato Bold,13"
if (cube eq "pwfs1") {
    set label 13 "Zstd and LZ4" at first 0.085,1.003 tc rgb muted font "Lato,12.5"
} else {
    set label 13 "LZ4" at first time_ns[control(1)]/t0*1.08, fraction[control(1)] tc rgb muted font "Lato,12.5"
    set label 15 "Zstd" at first time_ns[control(2)]/t0*1.08, fraction[control(2)] tc rgb muted font "Lato,12.5"
}
set label 14 "Both zlib controls" at first time_ns[control(3)]/t0, fraction[control(3)]+0.047 center tc rgb muted font "Lato,12.5"
set label "★" at first 1,fraction[1] center tc rgb blue font "DejaVu Sans,18" front
plot for [i=N:2:-1] '+' using (time_ns[i]/t0):(fraction[i]) every ::0::0 with points pt marker[i] ps (i<=3 ? 1.2 : four(i) ? 1.0 : 0.68) lw 1.2 lc rgb ink[i]

unset label
unset arrow 1
unset arrow 2
set tmargin at screen 0.382
set bmargin at screen 0.101
set label 20 "Packed XRIF and Rice  ·  Detail" at screen 0.078,0.430 font "Lato Bold,17" tc rgb dark
set xrange [detail_left:detail_right]
set yrange [detail_min:detail_max]
set ytics 0.02
set xtics ("0.1×" 0.1,"0.15×" 0.15,"0.2×" 0.2,"0.3×" 0.3,"0.5×" 0.5,"0.7×" 0.7,"1×" 1,"1.5×" 1.5,"2×" 2)
if (detail_left <= 0.07) { set xtics add ("0.08×" 0.08) }
set xlabel "Encode time relative to stock Rice (log scale)" tc rgb dark offset 0,-0.3
size(i) = (i<=3 ? 1.5 : (four(i) ? 1.22 : 0.82)*(cube eq "pwfs2" && i>control(2) ? 0.62 : 1))
set label "★" at first 1,fraction[1] center tc rgb blue font "DejaVu Sans,18" front
plot for [i=N:2:-1] '+' using (time_ns[i]/t0):(in_detail(i) ? fraction[i] : 1/0) every ::0::0 with points pt marker[i] ps size(i) lw 1.4 lc rgb ink[i]
unset multiplot
set output
