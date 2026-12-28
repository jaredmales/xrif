# Run gnuplot jxl.gp from benchmarks/plots. All references come from this sweep.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
load "camera_data.gp"
array cameras[3] = ["PWFS1","PWFS2","Science"]
array names[4] = ["Stock Rice","XRIF Rice","JPEG XL e1","LZ4 + BITPACK"]
array ink[4] = ["#1858AC","#1858AC","#008568","#C83D38"]
array marks[7] = [0,13,12,7,6,5,4]
array enc[21]
array dec[21]
array percent[21]
array predictor[3]
array lo[3]
array hi[3]
row(i) = 1+int(i/2)
index_of(c,i) = 7*(c-1)+i
rate(c,t) = raw[c]*1e9/(1048576.*t)
data = "jxl.csv"
stats data using 5 nooutput
if (STATS_records != 21) { exit error "Expected 21 JPEG XL comparison cases" }
xmin = 0.05
xmax = 2
do for [c=1:3] {
    lo[c] = 1000
    hi[c] = 0
    base = index_of(c,1)
    do for [i=1:7] {
        j = index_of(c,i)
        codec = word("stock-rice xrif-rice jxl lz4",row(i))
        team = i>1 && i%2==1 ? 4 : 1
        stats data using (strcol(1) eq cube_name(c) && strcol(2) eq codec && $5==team && \
            strcol(6) eq fp[c] && $7==raw[c] ? (pred=strcol(3),packing=strcol(4),bytes=$8,d=$16,$9) : 1/0) nooutput
        if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || d<=0 || bytes<=0) {
            exit error sprintf("Invalid %s / %s / %d measurement",cube_name(c),codec,team)
        }
        if (i<=5) {
            if (packing ne "none" || pred ne (i==1 ? "adjacent" : "none")) { exit error "Unexpected transform" }
        } else {
            if (packing ne "bitpack" || (pred ne "auto-previous" && pred ne "auto-pixell" && pred ne "auto-mean")) { exit error "Expected automatic BITPACK" }
            if (i==6) { predictor[c] = pred }
            if (pred ne predictor[c]) { exit error "Different predictors across workers" }
        }
        enc[j] = STATS_min
        dec[j] = d
        percent[j] = 100.*bytes/raw[c]
        if (team==4 && percent[j]!=percent[j-1]) { exit error "Different sizes across workers" }
        if (percent[j]<lo[c]) { lo[c] = percent[j] }
        if (percent[j]>hi[c]) { hi[c] = percent[j] }
        do for [k=1:2] {
            x = k==1 ? enc[j]/enc[base] : dec[j]/dec[base]
            if (x*1.18>xmax) { xmax = x*1.18 }
            if (x/1.18<xmin) { xmin = x/1.18 }
        }
    }
    lo[c] = floor(lo[c])-1
    hi[c] = ceil(hi[c])+1
}
dark = "#182B40"
muted = "#516579"
line = "#C9D5DF"
set term pdfcairo size 15in,10.3in font "Lato,14" noenhanced
set output "jxl.pdf"
unset key
set border 3 lc rgb "#8FA1B2" lw 0.8
set tics out nomirror scale 0.35 tc rgb muted font "Lato,12"
set grid xtics ytics back lw 0.5 lc rgb "#DCE3EC"
set logscale x
set xrange [xmin:xmax]
set xtics ("0.03×" 0.03,"0.06×" 0.06,"0.1×" 0.1,"0.2×" 0.2,"0.5×" 0.5,"1×" 1,"2×" 2,"4×" 4,"8×" 8)
set format y "%.0f%%"
set ytics 2
set multiplot
do for [c=1:3] {
    base = index_of(c,1)
    top = 0.842-(c-1)*0.257
    set tmargin at screen top-0.034
    set bmargin at screen top-0.190
    set yrange [lo[c]:hi[c]]
    do for [k=1:2] {
        unset label
        unset arrow
        left = 0.066+(k-1)*0.260
        set lmargin at screen left
        set rmargin at screen left+0.213
        if (k==1) {
            if (c==1) {
                set label "JPEG XL   /   Lossless effort 1" at screen 0.035,0.951 tc rgb dark font "Lato Bold,28"
                set label "Full INT16 cubes    /    One JPEG XL image per plane    /    Median of six runs" at screen 0.036,0.902 tc rgb muted
                set label "Faster to the left    ·    Smaller payloads below" at screen 0.964,0.948 right tc rgb dark font "Lato Bold,16"
                set label "★  Stock Rice     /     Filled symbols  1 worker     /     Open symbols  4 workers" at screen 0.964,0.902 right tc rgb muted
            }
            set arrow from screen 0.035,top+0.025 to screen 0.964,top+0.025 nohead lc rgb line
            set label cameras[c] at screen 0.036,top tc rgb dark font "Lato Bold,18"
            set label "Encode time" at screen 0.279,top right tc rgb dark font "Lato Bold,15"
            set label "Decode time" at screen 0.539,top right tc rgb dark font "Lato Bold,15"
            set label "Codec" at screen 0.565,top tc rgb muted font "Lato Bold,14"
            set label "Payload" at screen 0.735,top right tc rgb muted font "Lato Bold,13"
            do for [op=1:2] {
                edge = 0.848+(op-1)*0.116
                set label (op==1 ? "Encode" : "Decode") at screen edge-0.024,top center tc rgb dark font "Lato Bold,14"
                set label "1 worker" at screen edge-0.050,top-0.032 right tc rgb muted font "Lato,12"
                set label "4 workers" at screen edge,top-0.032 right tc rgb muted font "Lato,12"
            }
            do for [m=1:4] {
                i = m==1 ? 1 : 2*m-2
                j = index_of(c,i)
                y = top-0.065-(m-1)*0.039
                if (m==1) {
                    set label "★" at screen 0.569,y center tc rgb ink[m] font "DejaVu Sans,15" front
                } else {
                    set label "" at screen 0.569,y point pt marks[i] ps 1.1 lc rgb ink[m] front
                }
                set label names[m] at screen 0.583,y tc rgb dark font "Lato,13"
                set label sprintf("%.2f%%",percent[j]) at screen 0.735,y right tc rgb dark font "Lato,13"
                do for [op=1:2] {
                    edge = 0.848+(op-1)*0.116
                    set label sprintf("%.1f",rate(c,op==1 ? enc[j] : dec[j])) at screen edge-0.050,y right tc rgb dark font "Lato,13"
                    set label (m==1 ? "—" : sprintf("%.1f",rate(c,op==1 ? enc[j+1] : dec[j+1]))) at screen edge,y right tc rgb dark font "Lato,13"
                }
            }
            set label "LZ4 predictor    /    ".(predictor[c] eq "auto-mean" ? "MEAN" : (predictor[c] eq "auto-pixell" ? "PIXELL" : "PREVIOUS")) at screen 0.565,top-0.208 tc rgb muted font "Lato,12"
            if (c==3) {
                set label "Time relative to stock Rice (log scale)     /     Payload as a percentage of raw bytes" at screen 0.035,0.045 tc rgb muted font "Lato,12.5"
                set label "Throughput in raw MiB/s     /     1 or 4 workers" at screen 0.964,0.045 right tc rgb muted font "Lato,12.5"
            }
        }
        set arrow from first 1,graph 0 to first 1,graph 1 nohead dt (4,4) lc rgb ink[1] back
        set arrow from graph 0,first percent[base] to graph 1,first percent[base] nohead dt (4,4) lc rgb ink[1] back
        set label "★" at first 1,percent[base] center tc rgb ink[1] font "DejaVu Sans,17" front
        t(j) = k==1 ? enc[j]/enc[base] : dec[j]/dec[base]
        do for [i=2:6:2] {
            j = index_of(c,i)
            set arrow from first t(j),percent[j] to first t(j+1),percent[j] nohead lw 1.6 lc rgb ink[row(i)] back
        }
        plot for [i=2:7] '+' using (t(index_of(c,i))):(percent[index_of(c,i)]) every ::0::0 \
            with points pt marks[i] ps (i%2==1 ? 1.6 : 1.2) lw 1.5 lc rgb ink[row(i)]
    }
}
unset multiplot
set output
