# Run gnuplot bitpack_auto_rice.gp from benchmarks/plots to render both directions.
reset
set encoding utf8
load "bitpack_auto_data.gp"

# Keep the original stock reference and use the paired run for both optimized points.
workers_file = "optimized_rice_workers.csv"
stats workers_file using 5 nooutput
if (STATS_records!=6) { exit error "Expected six optimized Rice cases" }
array rice_encode[9]
array rice_decode[9]
array rice_bytes[3]
do for [c=1:3] {
    file = cube_name(c)."_rice.csv"
    base = 3*c-2
    stats file using (strcol(1) eq "stock-rice" && strcol(2) eq "adjacent" && $3==1 && \
        strcol(4) eq fp[c] && $5==raw[c] ? (bytes=$6,dec=$14,$7) : 1/0) nooutput
    if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes<=0) {
        exit error "Invalid stock Rice reference in ".file
    }
    rice_bytes[c] = bytes
    rice_encode[base] = STATS_min / 1e6
    rice_decode[base] = dec / 1e6
    do for [w=1:2] {
        team = w==1 ? 1 : 4
        stats workers_file using (strcol(1) eq cube_name(c) && strcol(2) eq "optimized-rice" && \
            strcol(3) eq "adjacent" && strcol(4) eq "none" && $5==team && strcol(6) eq fp[c] && \
            $7==raw[c] ? (bytes=$8,dec=$16,$9) : 1/0) nooutput
        if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes!=rice_bytes[c]) {
            exit error sprintf("Invalid optimized Rice measurement for %s / %d workers",cube_name(c),team)
        }
        rice_encode[base+w] = STATS_min / 1e6
        rice_decode[base+w] = dec / 1e6
    }
}

dark = "#182B40"
muted = "#516579"
blue = "#1858AC"
line = "#C9D5DF"
array colors[6] = [blue,blue,"#C83D38","#8049AF","#008568","#BD6400"]
# The stock star is a text glyph. Paired symbols are filled for one worker and open for four.
array marks[11] = [0,13,12,5,4,7,6,9,8,15,14]
array relative_time[11]
array fraction[11]
array ymin[3] = [51.5,45.5,49.5]
array ymax[3] = [56.9,52.5,54.5]
section(i) = 1+int(i/2)
open_mark(i) = i>1 && i%2==1
point_size(i) = i<=3 ? 1.7 : (open_mark(i) ? (i==11 ? 2.1 : 1.6) : 1.2)
set term pdfcairo size 14.5in,10.8in font "Lato,14" noenhanced
unset key
set border 3 lc rgb "#8FA1B2" lw 0.8
set tics out nomirror scale 0.35 tc rgb muted font "Lato,12"
set grid xtics ytics back lw 0.5 lc rgb "#DCE3EC"
set logscale x
xmin = 0.055
xmax = 1.16
set xrange [xmin:xmax]
set xtics ("0.06×" 0.06,"0.08×" 0.08,"0.1×" 0.1,"0.15×" 0.15,"0.2×" 0.2,"0.3×" 0.3,"0.5×" 0.5,"0.7×" 0.7,"1×" 1)
set format y "%.0f%%"
set ytics 1
set lmargin at screen 0.071
set rmargin at screen 0.527
set ylabel "Payload / raw" tc rgb dark
do for [direction=1:2] {
    encoding = direction==1
    operation = encoding ? "Encode" : "Decode"
    set output "bitpack_auto_rice_".(encoding ? "encode" : "decode").".pdf"
    set multiplot
    do for [c=1:3] {
        unset label
        unset arrow
        base = 3*c-2
        ref = encoding ? rice_encode[base] : rice_decode[base]
        do for [i=1:11] {
            if (i<=3) {
                t = encoding ? rice_encode[base+i-1] : rice_decode[base+i-1]
                bytes = rice_bytes[c]
            } else {
                j = 8*(c-1)+i-3
                t = encoding ? encode[j] : decode[j]
                bytes = payload[4*(c-1)+section(i)-2]
            }
            relative_time[i] = t/ref
            fraction[i] = 100.*bytes/raw[c]
            if (relative_time[i]<=xmin || relative_time[i]>=xmax || fraction[i]<=ymin[c] || fraction[i]>=ymax[c]) {
                exit error "Expand ".operation." axes for ".cameras[c]
            }
        }
        top = 0.865 - (c-1)*0.269
        set tmargin at screen top-0.032
        set bmargin at screen top-0.225
        set yrange [ymin[c]:ymax[c]]
        if (c==1) {
            set label "BITPACK   /   ".operation." time vs. Rice" at screen 0.038,0.953 tc rgb dark font "Lato Bold,28"
            set label "Automatic prediction    /    Full INT16 cubes    /    Median of six runs" at screen 0.039,0.906 tc rgb muted
            set label "Faster to the left    ·    Smaller payloads below" at screen 0.965,0.948 right tc rgb dark font "Lato Bold,16"
            set label "★  Stock Rice     /     Filled symbols  1 worker     /     Open symbols  4 workers" at screen 0.965,0.906 right tc rgb muted
        }
        set arrow from screen 0.039,top+0.021 to screen 0.965,top+0.021 nohead lc rgb line
        set label cameras[c] at screen 0.071,top-0.004 tc rgb dark font "Lato Bold,18"
        set label (predictor[c] eq "auto-pixell" ? "PIXELL" : "PREVIOUS") at screen 0.166,top-0.004 tc rgb muted font "Lato Bold,13"
        set label sprintf("Stock Rice    ·    %.2f ms",ref) at screen 0.527,top-0.004 right tc rgb blue font "Lato Bold,14"
        set label "Codec" at screen 0.557,top-0.004 tc rgb muted font "Lato Bold,13"
        set label "1 worker" at screen 0.730,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "4 workers" at screen 0.803,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "% of raw" at screen 0.880,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "vs. Rice" at screen 0.965,top-0.004 right tc rgb muted font "Lato Bold,13"
        do for [k=1:6] {
            i = k==1 ? 1 : 2*k-2
            y = top-0.044-(k-1)*0.0335
            title = k==1 ? "Stock Rice" : (k==2 ? "Optimized Rice" : names[k-2])
            if (k==1) {
                set label "★" at screen 0.563,y center tc rgb blue font "DejaVu Sans,15" front
            } else {
                set label "" at screen 0.563,y point pt marks[i] ps 1.15 lc rgb colors[k] front
            }
            set label title at screen 0.577,y tc rgb dark font "Lato,13"
            set label sprintf("%.3f×",relative_time[i]) at screen 0.730,y right tc rgb dark
            set label (k==1 ? "—" : sprintf("%.3f×",relative_time[i+1])) at screen 0.803,y right tc rgb dark
            set label sprintf("%.3f%%",fraction[i]) at screen 0.880,y right tc rgb dark
            set label sprintf("%+.3f%%",100.*(fraction[i]/fraction[1]-1)) at screen 0.965,y right tc rgb (fraction[i]<fraction[1] ? "#008568" : muted)
        }
        set arrow from first 1,graph 0 to first 1,graph 1 nohead dt (4,4) lc rgb blue back
        set arrow from graph 0,first fraction[1] to graph 1,first fraction[1] nohead dt (4,4) lc rgb blue back
        set label "★" at first 1,fraction[1] center tc rgb blue font "DejaVu Sans,18" front
        # Connect only the two worker counts for each method.
        do for [k=1:5] {
            i = 2*k
            set arrow from first relative_time[i],fraction[i] to first relative_time[i+1],fraction[i] nohead lw 1.5 lc rgb (i==2 ? blue : "#A2B3C5") back
        }
        if (c==3) {
            set label operation." time relative to stock Rice (log scale)" at screen 0.299,0.048 center tc rgb dark font "Lato Bold,14"
            set label "Times are relative to stock Rice. The last column shows the change in bytes." at screen 0.557,0.059 tc rgb muted font "Lato,12.5"
            set label "Four-worker Rice decode uses 30 bytes of restart data outside the payload." at screen 0.557,0.032 tc rgb muted font "Lato,12.5"
        }
        plot for [i=2:11] '+' using (relative_time[i]):(fraction[i]) every ::0::0 with points pt marks[i] ps point_size(i) lw 1.6 lc rgb colors[section(i)]
    }
    unset multiplot
    set output
}
