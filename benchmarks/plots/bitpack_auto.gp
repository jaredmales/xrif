# Run gnuplot bitpack_auto.gp from benchmarks/plots.
reset
set encoding utf8
load "bitpack_auto_data.gp"

dark = "#182B40"
muted = "#516579"
line = "#C9D5DF"
blue = "#4264AC"
teal = "#008568"
set term pdfcairo size 14.5in,(combined ? 15.5 : 11) in font "Lato,14" noenhanced
set output (mean_comparison ? "mean.pdf" : "bitpack_auto.pdf")
unset key
unset border
unset xtics
unset ytics
set xrange [0:1]
set yrange [0:1]
heading = mean_comparison ? "Mean image prediction" : "Automatic prediction"
if (combined) { heading = "Automatic prediction, sampled MEAN and JPEG XL" }
set label "BITPACK   /   ".heading at screen 0.037,0.946 tc rgb dark font "Lato Bold,28"
detail = mean_comparison ? "MEAN includes computing and storing the PIXELL reference" : "Encode time includes predictor selection"
if (combined) { detail = "MEAN averages 100 frames    /    JPEG XL uses lossless effort 1" }
set label "Full INT16 cubes    /    Six verified round trips per case    /    ".detail at screen 0.038,0.892 tc rgb muted
do for [k=1:2] {
    left = k==1 ? 0.171 : 0.482
    set label "1 worker" at screen left+0.221,0.815 right tc rgb blue font "Lato Bold,13"
    set label "4 workers" at screen left+0.288,0.815 right tc rgb teal font "Lato Bold,13"
}
set arrow from screen 0.038,0.859 to screen 0.963,0.859 nohead lc rgb line
set label (mean_comparison || combined ? "Codec / Predictor" : "Codec") at screen 0.038,0.815 tc rgb dark font "Lato Bold,16"
set label "Median encode (ms)" at screen 0.171,0.815 tc rgb dark font "Lato Bold,16"
set label "Median decode (ms)" at screen 0.482,0.815 tc rgb dark font "Lato Bold,16"
set label "Payload bytes" at screen 0.895,0.815 right tc rgb dark font "Lato Bold,15"
set label "% of raw" at screen 0.963,0.815 right tc rgb dark font "Lato Bold,14"
group_digits(s) = strlen(s)>3 ? group_digits(s[1:strlen(s)-3]).",".s[strlen(s)-2:*] : s
bytes_label(n) = group_digits(sprintf("%.0f",n))
do for [c=1:3] {
    top = 0.756 - (c-1)*0.231
    set object rect from screen 0.037,top-0.019 to screen 0.964,top+0.019 fc rgb "#EFF4F8" fs solid noborder behind
    set label cameras[c] at screen 0.046,top tc rgb dark font "Lato Bold,15"
    if (!mean_comparison) {
        auto_name = predictor[c] eq "auto-mean" ? "MEAN" : (predictor[c] eq "auto-pixell" ? "PIXELL" : "PREVIOUS")
        set label (combined ? "AUTO   /   ".auto_name : auto_name) at screen 0.171,top tc rgb dark font "Lato Bold,13"
    }
    set label bytes_label(raw[c])." raw bytes" at screen 0.956,top right tc rgb muted font "Lato,13"
    do for [m=1:methods] {
        row = methods*(c-1)+m
        y = combined ? top-0.031-0.0188*(m-1) : top-(mean_comparison ? 0.032 : 0.038)*m
        if ((mean_comparison && m%3==0) || word(predictors,m) eq "mean-100") {
            set label names[m] at screen 0.046,y tc rgb teal font "Lato Bold,13"
        } else {
            set label names[m] at screen 0.046,y tc rgb dark font (mean_comparison ? "Lato,13" : "Lato,14")
        }
        set label bytes_label(payload[row]) at screen 0.895,y right tc rgb dark
        set label sprintf("%.2f%%",100.*payload[row]/raw[c]) at screen 0.963,y right tc rgb muted
        do for [w=1:2] {
            i = 2*(row-1)+w
            ink = w==1 ? blue : teal
            bar = y + (w==1 ? 1 : -1)*(combined ? 0.0038 : 0.006)
            half = combined ? 0.0028 : 0.0045
            do for [k=1:2] {
                left = k==1 ? 0.171 : 0.482
                value = k==1 ? encode[i] : decode[i]
                right = left + 0.149*value/(k==1 ? longest_encode[c] : longest_decode[c])
                set object rect from screen left,bar-half to screen right,bar+half fc rgb ink fs solid noborder
                set label sprintf("%.2f",value) at screen left+0.154+0.067*w,y right tc rgb ink font "Lato,13.5"
            }
        }
    }
}
set arrow from screen 0.038,0.075 to screen 0.963,0.075 nohead lc rgb line
set label "Each cube has separate linear scales for encode and decode. Shorter is faster." at screen 0.038,0.038 tc rgb muted font "Lato,12.5"
set label "Payload sizes agree at both worker counts." at screen 0.963,0.038 right tc rgb muted font "Lato,12.5"
plot NaN
set output
