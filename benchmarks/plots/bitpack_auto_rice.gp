# Run gnuplot bitpack_auto_rice.gp from benchmarks/plots to render both directions.
reset
set encoding utf8
load "bitpack_auto_data.gp"
if (combined) { rice_file = data }
load "rice_data.gp"

dark = "#182B40"
muted = "#516579"
blue = "#1858AC"
line = "#C9D5DF"
rows = methods+2
points = 2*rows-1
array colors[12] = [blue,blue,"#C83D38","#007D9D","#8049AF","#008568","#BD6400","#C12570","#31552B","#195A9A","#9C4217","#4A566C"]
# The stock star is a text glyph. Paired symbols are filled for one worker and open for four.
array marks[23] = [0,13,12,5,4,11,10,7,6,9,8,15,14,5,4,7,6,9,8,15,14,11,10]
array relative_time[points]
array fraction[points]
array ymin[3] = [51.5,45.5,49.5]
array ymax[3] = [combined ? 63.0 : 56.9,52.5,54.5]
section(i) = 1+int(i/2)
open_mark(i) = i>1 && i%2==1
point_size(i) = i<=3 ? 1.7 : (open_mark(i) ? (marks[i]==14 || marks[i]==10 ? 2.1 : 1.6) : 1.2)
set term pdfcairo size 14.5in,(combined ? 16.3 : 11.6) in font "Lato,14" noenhanced
unset key
set border 3 lc rgb "#8FA1B2" lw 0.8
set tics out nomirror scale 0.35 tc rgb muted font "Lato,12"
set grid xtics ytics back lw 0.5 lc rgb "#DCE3EC"
set logscale x
xmin = 0.050
set format y "%.0f%%"
set lmargin at screen 0.071
set rmargin at screen 0.527
set ylabel "Payload / raw" tc rgb dark
do for [direction=1:2] {
    encoding = direction==1
    operation = encoding ? "Encode" : "Decode"
    # LZ4HC can take several times the stock encode time. Keep one scale across cameras.
    xmax = 1.16
    do for [c=1:3] {
        base = 3*c-2
        slowest = encoding ? longest_encode[c]/rice_encode[base] : longest_decode[c]/rice_decode[base]
        if (1.16*slowest>xmax) { xmax = 1.16*slowest }
    }
    if (xmax>5 && xmax<10) { xmax = 10 }
    set xrange [xmin:xmax]
    set xtics ("0.06×" 0.06,"0.1×" 0.1,"0.2×" 0.2,"0.3×" 0.3,"0.5×" 0.5,"1×" 1,"2×" 2,"3×" 3,"5×" 5,"10×" 10,"20×" 20,"50×" 50)
    if (xmax<2) { set xtics add ("0.08×" 0.08,"0.15×" 0.15,"0.7×" 0.7) }
    set output "bitpack_auto_rice_".(encoding ? "encode" : "decode").".pdf"
    set multiplot
    do for [c=1:3] {
        unset label
        unset arrow
        base = 3*c-2
        ref = encoding ? rice_encode[base] : rice_decode[base]
        do for [i=1:points] {
            if (i<=3) {
                t = encoding ? rice_encode[base+i-1] : rice_decode[base+i-1]
                bytes = rice_bytes[base+i-1]
            } else {
                j = 2*methods*(c-1)+i-3
                t = encoding ? encode[j] : decode[j]
                bytes = payload[methods*(c-1)+section(i)-2]
            }
            relative_time[i] = t/ref
            fraction[i] = 100.*bytes/raw[c]
            if (fraction[i]<ymin[c]+0.4) { ymin[c]=floor(fraction[i]-0.4) }
            if (relative_time[i]<=xmin || relative_time[i]>=xmax || fraction[i]<=ymin[c] || fraction[i]>=ymax[c]) {
                exit error "Expand ".operation." axes for ".cameras[c]
            }
        }
        top = 0.865 - (c-1)*0.269
        set tmargin at screen top-0.032
        set bmargin at screen top-0.225
        set yrange [ymin[c]:ymax[c]]
        set ytics 1
        if (ymax[c]-ymin[c]>8) { set ytics 2 }
        if (c==1) {
            set label "BITPACK   /   ".operation." time vs. Rice" at screen 0.038,0.953 tc rgb dark font "Lato Bold,28"
            detail = combined ? "XRIF AUTO, sampled MEAN and JPEG XL    /    Median of six runs" : "Automatic prediction    /    Full INT16 cubes    /    Median of six runs"
            set label detail at screen 0.039,0.906 tc rgb muted
            set label "Faster to the left    ·    Smaller payloads below" at screen 0.965,0.948 right tc rgb dark font "Lato Bold,16"
            set label "★  Stock Rice     /     Filled symbols  1 worker     /     Open symbols  4 workers" at screen 0.965,0.906 right tc rgb muted
        }
        set arrow from screen 0.039,top+0.021 to screen 0.965,top+0.021 nohead lc rgb line
        set label cameras[c] at screen 0.071,top-0.004 tc rgb dark font "Lato Bold,18"
        auto_name = predictor[c] eq "auto-mean" ? "MEAN" : (predictor[c] eq "auto-pixell" ? "PIXELL" : "PREVIOUS")
        set label (combined ? "AUTO   /   ".auto_name : auto_name) at screen 0.166,top-0.004 tc rgb muted font "Lato Bold,13"
        set label sprintf("Stock Rice    ·    %.2f ms",ref) at screen 0.527,top-0.004 right tc rgb blue font "Lato Bold,14"
        set label (combined ? "Codec / Predictor" : "Codec") at screen 0.557,top-0.004 tc rgb muted font "Lato Bold,13"
        set label "1 worker" at screen 0.730,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "4 workers" at screen 0.803,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "% of raw" at screen 0.880,top-0.004 right tc rgb muted font "Lato Bold,13"
        set label "vs. Rice" at screen 0.965,top-0.004 right tc rgb muted font "Lato Bold,13"
        do for [k=1:rows] {
            i = k==1 ? 1 : 2*k-2
            y = top-(combined ? 0.033+0.0173*(k-1) : 0.042+0.0285*(k-1))
            title = k==1 ? "Stock Rice" : (k==2 ? "XRIF Rice" : names[k-2])
            if (k==1) {
                set label "★" at screen 0.563,y center tc rgb blue font "DejaVu Sans,15" front
            } else {
                set label "" at screen 0.563,y point pt marks[i] ps 1.15 lc rgb colors[k] front
            }
            set label title at screen 0.577,y tc rgb dark font (combined ? "Lato,12" : "Lato,13")
            set label sprintf("%.3f×",relative_time[i]) at screen 0.730,y right tc rgb dark
            set label (k==1 ? "—" : sprintf("%.3f×",relative_time[i+1])) at screen 0.803,y right tc rgb dark
            set label sprintf("%.3f%%",fraction[i]) at screen 0.880,y right tc rgb dark
            set label sprintf("%+.3f%%",100.*(fraction[i]/fraction[1]-1)) at screen 0.965,y right tc rgb (fraction[i]<fraction[1] ? "#008568" : muted)
        }
        set arrow from first 1,graph 0 to first 1,graph 1 nohead dt (4,4) lc rgb blue back
        set arrow from graph 0,first fraction[1] to graph 1,first fraction[1] nohead dt (4,4) lc rgb blue back
        set label "★" at first 1,fraction[1] center tc rgb blue font "DejaVu Sans,18" front
        # Connect only the two worker counts for each method.
        do for [k=1:rows-1] {
            i = 2*k
            set arrow from first relative_time[i],fraction[i] to first relative_time[i+1],fraction[i] nohead lw 1.5 lc rgb (i==2 ? blue : "#A2B3C5") back
        }
        if (c==3) {
            set label operation." time relative to stock Rice (log scale)" at screen 0.299,0.048 center tc rgb dark font "Lato Bold,14"
            set label "Times are relative to stock Rice. The last column shows the change in bytes." at screen 0.557,0.059 tc rgb muted font "Lato,12.5"
            note = combined ? "MEAN averages 100 frames. JPEG XL uses lossless effort 1." : "XRIF Rice includes the chunk directory at both worker counts."
            set label note at screen 0.557,0.032 tc rgb muted font "Lato,12.5"
        }
        plot for [i=2:points] '+' using (relative_time[i]):(fraction[i]) every ::0::0 with points pt marks[i] ps point_size(i) lw 1.6 lc rgb colors[section(i)]
    }
    unset multiplot
    set output
}
