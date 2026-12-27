# Run gnuplot bitpack_auto.gp from benchmarks/plots.
reset
set encoding utf8
load "bitpack_auto_data.gp"

dark = "#182B40"
muted = "#516579"
line = "#C9D5DF"
blue = "#4264AC"
teal = "#008568"
set term pdfcairo size 14.5in,11in font "Lato,14" noenhanced
set output "bitpack_auto.pdf"
unset key
unset border
unset xtics
unset ytics
set xrange [0:1]
set yrange [0:1]
set label "BITPACK   /   Automatic prediction" at screen 0.037,0.946 tc rgb dark font "Lato Bold,28"
set label "Full INT16 cubes    /    Six verified round trips per case    /    Encode time includes predictor selection" at screen 0.038,0.892 tc rgb muted
do for [k=1:2] {
    left = k==1 ? 0.171 : 0.482
    set label "1 worker" at screen left+0.221,0.815 right tc rgb blue font "Lato Bold,13"
    set label "4 workers" at screen left+0.288,0.815 right tc rgb teal font "Lato Bold,13"
}
set arrow from screen 0.038,0.859 to screen 0.963,0.859 nohead lc rgb line
set label "Codec" at screen 0.038,0.815 tc rgb dark font "Lato Bold,16"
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
    set label (predictor[c] eq "auto-pixell" ? "PIXELL" : "PREVIOUS") at screen 0.171,top tc rgb dark font "Lato Bold,13"
    set label bytes_label(raw[c])." raw bytes" at screen 0.956,top right tc rgb muted font "Lato,13"
    do for [m=1:methods] {
        row = methods*(c-1)+m
        y = top-0.038*m
        set label names[m] at screen 0.046,y tc rgb dark font "Lato,14"
        set label bytes_label(payload[row]) at screen 0.895,y right tc rgb dark
        set label sprintf("%.2f%%",100.*payload[row]/raw[c]) at screen 0.963,y right tc rgb muted
        do for [w=1:2] {
            i = 2*(row-1)+w
            ink = w==1 ? blue : teal
            bar = y + (w==1 ? 0.006 : -0.006)
            do for [k=1:2] {
                left = k==1 ? 0.171 : 0.482
                value = k==1 ? encode[i] : decode[i]
                right = left + 0.149*value/(k==1 ? longest_encode[c] : longest_decode[c])
                set object rect from screen left,bar-0.0045 to screen right,bar+0.0045 fc rgb ink fs solid noborder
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
