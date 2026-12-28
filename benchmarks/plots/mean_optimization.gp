# Run gnuplot mean_optimization.gp in benchmarks/plots.
reset
set encoding utf8
set datafile separator comma
set datafile columnheaders
load "camera_data.gp"
if (!exists("paired")) { paired = 0 }
data = paired ? "mean_interleaved.csv" : "mean_optimization.csv"
stats data using (paired ? $3 : $5) nooutput
if (STATS_records != (paired ? 576 : 48)) { exit error "Incomplete mean measurements" }
array frames[3] = [512,1024,16]
array ratios[96]
array baseline[24]
array times[96]
array sizes[6]
array cameras[3] = ["PWFS1","PWFS2","Science"]
array colors[3] = ["#4264AC","#B65B1A","#008568"]
array labels[3] = ["Fused","Tiled","Stream"]
idx(row,op,m) = (row-1)*8+(op-1)*4+m
change(row,op,m) = 100.*(ratios[idx(row,op,m)]-1.)
extent = 10
do for [row=1:12] {
    c = 1+int((row-1)/4)
    codec = (row-1)%4<2 ? "lz4" : "zstd"
    team = row%2==1 ? 1 : 4
    group = 1+int((row-1)/2)
    do for [m=1:4] {
        mode = word("mean-staged mean-fused mean-tiled mean",m)
        if (!paired && m==4) { mode = "mean-0" }
        if (paired) {
            do for [op=1:2] {
                col = op+9
                do for [r=1:12] {
                    stats data using (strcol(1) eq cube_name(c) && strcol(2) eq codec && $3==frames[c] && \
                        $4==team && strcol(5) eq mode && $6==r ? (bytes=$9,column(col)) : 1/0) nooutput
                    if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || bytes<=0) { exit error "Invalid paired timing" }
                    if (m==1 && team==1 && op==1 && r==1) { sizes[group] = bytes }
                    if (sizes[group]!=bytes) { exit error "Mismatched paired payloads" }
                    if (m==1) { baseline[12*(op-1)+r] = STATS_min }
                }
                stats data using (strcol(1) eq cube_name(c) && strcol(2) eq codec && $4==team && strcol(5) eq mode ? \
                    column(col)/baseline[12*(op-1)+int($6)] : 1/0) nooutput
                ratios[idx(row,op,m)] = STATS_median
                if (m==1) {
                    stats baseline using (int($0/12)==op-1 ? $2 : 1/0) nooutput
                    times[idx(row,op,1)] = STATS_median/1e6
                }
            }
        } else {
            stats data using (strcol(1) eq cube_name(c) && strcol(2) eq codec && strcol(3) eq mode && \
                strcol(4) eq "bitpack" && $5==team && strcol(6) eq fp[c] && $7==raw[c] ? (bytes=$8,dec=$16,$9) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes<=0) {
                exit error sprintf("Invalid %s / %s / %s / %d measurement",cube_name(c),codec,mode,team)
            }
            times[idx(row,1,m)] = STATS_min / 1e6
            times[idx(row,2,m)] = dec / 1e6
            do for [op=1:2] {
                ratios[idx(row,op,m)] = times[idx(row,op,m)]/times[idx(row,op,1)]
            }
        }
        if (team==1 && m==1) { sizes[group] = bytes }
        if (sizes[group]!=bytes) { exit error "Different mean payload sizes" }
        do for [op=1:2] {
            if (abs(change(row,op,m))>extent) { extent = abs(change(row,op,m)) }
        }
    }
}
extent = 5*ceil(extent/5.)
dark = "#182B40"
muted = "#516579"
line = "#C9D5DF"
set term pdfcairo size 15in,10.2in font "Lato,14" noenhanced
set output (paired ? "mean_interleaved.pdf" : "mean_optimization.pdf")
unset key
unset border
unset tics
set xrange [0:1]
set yrange [0:1]
set label "MEAN   /   BITPACK implementation comparison" at screen 0.035,0.946 tc rgb dark font "Lato Bold,27"
detail = paired ? "Time vs. staged MEAN    /    Median of 12 paired ratios    /    Rotating order    /    Same worker count" : "Time vs. staged MEAN    /    Six runs per case    /    Sequential timings are sensitive to system load"
set label detail at screen 0.036,0.89 tc rgb muted
set label "←  Faster        Slower  →" at screen 0.963,0.944 right tc rgb dark font "Lato Bold,17"
set label "Negative values mean less time" at screen 0.963,0.89 right tc rgb muted
set arrow from screen 0.035,0.859 to screen 0.965,0.859 nohead lc rgb line
set label "Codec" at screen 0.042,0.784 tc rgb dark font "Lato Bold,14"
set label "Workers" at screen 0.138,0.784 center tc rgb dark font "Lato Bold,14"
do for [op=1:2] {
    left = 0.18+(op-1)*0.405
    mid = left+0.087
    set label (op==1 ? "Encode" : "Decode") at screen left,0.822 tc rgb dark font "Lato Bold,17"
    set label sprintf("−%g%%",extent) at screen left,0.784 tc rgb muted font "Lato,12"
    set label "0" at screen mid,0.784 center tc rgb muted font "Lato,12"
    set label sprintf("+%g%%",extent) at screen left+0.174,0.784 right tc rgb muted font "Lato,12"
    set label "Staged (ms)" at screen left+0.235,0.784 right tc rgb muted font "Lato Bold,12"
    do for [k=1:3] {
        set label labels[k] at screen left+0.235+0.049*k,0.784 right tc rgb colors[k] font "Lato Bold,13"
    }
}
do for [c=1:3] {
    top = 0.744-(c-1)*0.216
    set object rect from screen 0.035,top-0.016 to screen 0.965,top+0.016 fc rgb "#EFF4F8" fs solid noborder behind
    set label cameras[c] at screen 0.042,top tc rgb dark font "Lato Bold,15"
    if (paired) { set label sprintf("%d frames",frames[c]) at screen 0.957,top right tc rgb muted font "Lato,13" }
    do for [op=1:2] {
        left = 0.18+(op-1)*0.405
        mid = left+0.087
        set arrow from screen mid,top-0.02 to screen mid,top-0.191 nohead lc rgb muted lw 0.9 back
        do for [i=1:4] {
            row = (c-1)*4+i
            y = top-0.043*i
            if (op==1) {
                set label (i<=2 ? "LZ4" : "Zstd") at screen 0.042,y tc rgb dark
                set label (i%2==1 ? "1" : "4") at screen 0.138,y center tc rgb dark
            }
            set label sprintf("%.2f",times[idx(row,op,1)]) at screen left+0.235,y right tc rgb dark font "Lato,13"
            do for [k=1:3] {
                diff = change(row,op,k+1)
                bar = y+(2-k)*0.009
                xend = mid+0.087*diff/extent
                set arrow from screen mid,bar to screen xend,bar nohead lw 5 lc rgb colors[k]
                set label sprintf("%+.1f%%",diff) at screen left+0.235+0.049*k,y right tc rgb colors[k] font "Lato,13"
            }
        }
    }
}
set arrow from screen 0.035,0.113 to screen 0.965,0.113 nohead lc rgb line
set label "Fused" at screen 0.036,0.079 tc rgb colors[1] font "Lato Bold,14"
set label "Subtract or add the mean inside BITPACK" at screen 0.036,0.047 tc rgb muted font "Lato,13"
set label "Tiled" at screen 0.346,0.079 tc rgb colors[2] font "Lato Bold,14"
set label "Pack each tile as soon as its mean is ready" at screen 0.346,0.047 tc rgb muted font "Lato,13"
set label "Stream   /   default" at screen 0.664,0.079 tc rgb colors[3] font "Lato Bold,14"
set label "Compute means in tiles, then pack in frame order" at screen 0.664,0.047 tc rgb muted font "Lato,13"
plot NaN
set output
