# Run gnuplot zlib_adaptive.gp from benchmarks/plots after updating all three camera CSVs.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
array cameras[3] = ["PWFS1", "PWFS2", "Science"]
# Use gnuplot -e "pixell=1" to compare the spatial runs at matching worker counts.
spatial = exists("pixell") ? pixell : 0
suffix = spatial ? "_pixell" : ""
array files[3] = ["pwfs1_rice".suffix.".csv", "pwfs2_rice".suffix.".csv", "science_rice".suffix.".csv"]
array methods[3] = ["Bytepack", "Renibble", "Bitpack"]
array one[9]
array four[9]
array before[9]
array after[9]
array delta[9]
array times[4]
array sizes[4]

# Within each camera and method compare the same predictor, input and worker count.
do for [c=1:3] {
    do for [m=1:3] {
        row = 3*(c-1)+m
        method = word("bytepack renibble bitpack",m)
        do for [k=1:4] {
            codec = k<=2 ? "zlib" : "zlib-adaptive"
            workers = k%2==1 ? 1 : 4
            stats files[c] using (strcol(1) eq codec && strcol(2) eq method && $3==workers ? (fp=strcol(4),raw=$5,bytes=$6,$7) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || bytes<=0 || raw<=0) {
                exit error sprintf("Invalid %s / %s / %s / %d",cameras[c],method,codec,workers)
            }
            if (k==1 && m==1) { expected_fp=fp; expected_raw=raw }
            if (fp ne expected_fp || raw!=expected_raw) { exit error "Mismatched input for ".cameras[c] }
            sizes[k]=bytes
            times[k]=STATS_min/1e6
        }
        if (sizes[1]!=sizes[2] || sizes[3]!=sizes[4]) { exit error "Worker payloads differ for ".cameras[c] }
        one[row]=times[1]/times[3]
        four[row]=times[2]/times[4]
        before[row]=times[2]
        after[row]=times[4]
        delta[row]=100.*(sizes[3]/sizes[1]-1)
    }
}

dark = "#182B40"
muted = "#516579"
blue = "#1858AC"
teal = "#008568"
line = "#C9D5DF"
set term pdfcairo size 13.0in,8.5in font "Lato,14" noenhanced
set output "zlib_adaptive".suffix.".pdf"
unset key
unset border
unset ytics
set lmargin at screen 0.170
set rmargin at screen 0.647
set bmargin at screen 0.120
set tmargin at screen 0.780
set yrange [0.5:12.5]
# Keep the labels outside the points while preserving a common scale.
stats four using 2 nooutput
right = ceil(STATS_max+0.55)
set xrange [0:right]
set xtics 1,1,right nomirror scale 0 font "Lato,13" tc rgb muted
set format x "%g×"
set grid xtics back lc rgb "#DFE6ED"
set arrow from first 1,graph 0 to first 1,graph 1 nohead dt (5,4) lc rgb muted lw 1.2 back
set label "Adaptive zlib on three camera cubes" at screen 0.04,0.946 font "Lato Bold,28" tc rgb dark
set label sprintf("Full INT16 cubes    /    %s differencing    /    Median of six encodes",spatial ? "PIXELL" : "PREVIOUS") at screen 0.041,0.891 tc rgb muted
set label "1 worker" at screen 0.758,0.921 offset 1,0 point pt 7 ps 1.25 lc rgb blue tc rgb blue font "Lato Bold,14"
set label "4 workers" at screen 0.873,0.921 offset 1,0 point pt 6 ps 1.25 lc rgb teal tc rgb teal font "Lato Bold,14"
set arrow from screen 0.04,0.855 to screen 0.964,0.855 nohead lw 1 lc rgb line
set label "Encode speedup over ordinary zlib" at screen 0.04,0.814 font "Lato Bold,16" tc rgb dark
set label "4-worker encode time (ms)" at screen 0.782,0.814 center font "Lato Bold,14" tc rgb dark
set label "Payload" at screen 0.962,0.814 right font "Lato Bold,14" tc rgb dark
set label "Ordinary" at screen 0.752,first 12 right tc rgb muted font "Lato Bold,13"
set label "Adaptive" at screen 0.860,first 12 right tc rgb teal font "Lato Bold,13"
set label "Change" at screen 0.962,first 12 right tc rgb muted font "Lato Bold,13"
do for [c=1:3] {
    top = 12-4*(c-1)
    if (c>1) { set arrow from screen 0.04,first top+0.48 to screen 0.964,first top+0.48 nohead lc rgb line lw 0.7 back }
    set label cameras[c] at screen 0.04,first top font "Lato Bold,16" tc rgb dark
    do for [m=1:3] {
        i = 3*(c-1)+m
        y = top-m
        set label methods[m] at screen 0.054,first y tc rgb muted font "Lato,14"
        set arrow from first one[i],y to first four[i],y nohead lw 2.5 lc rgb line back
        set label sprintf("%.2f×",one[i]) at first 0.88,y right tc rgb blue font "Lato Bold,13" front
        set label "" at first one[i],y point pt 7 ps 1.15 lc rgb blue front
        set label sprintf("%.2f×",four[i]) at first four[i],y offset 1.6,0 tc rgb teal point pt 6 ps 1.2 lc rgb teal font "Lato Bold,13" front
        set label sprintf("%.2f",before[i]) at screen 0.752,first y right tc rgb dark
        set label sprintf("%.2f",after[i]) at screen 0.860,first y right tc rgb teal font "Lato Bold,14"
        set label sprintf("%+.3f%%",delta[i]) at screen 0.962,first y right tc rgb dark
    }
}
set label "Each speedup uses the same worker count for both encoders. Values above 1× are faster." at screen 0.04,0.040 tc rgb muted font "Lato,12.5"
set label "Negative changes mean smaller payloads." at screen 0.962,0.040 right tc rgb muted font "Lato,12.5"
plot NaN
set output
