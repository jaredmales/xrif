# Shared measurements for the automatic BITPACK figures. Times are in milliseconds.
set datafile separator comma
set datafile columnheaders
data = "bitpack_auto.csv"
load "camera_data.gp"
array cameras[3] = ["PWFS1","PWFS2","Science"]
codecs = "lz4 lz4hc zstd zlib-adaptive hybrid"
methods = words(codecs)
array names[methods] = ["LZ4","LZ4HC","Zstd","Adaptive zlib","Hybrid"]
array predictor[3]
array payload[3*methods]
array encode[6*methods]
array decode[6*methods]
array longest_encode[3]
array longest_decode[3]

# Join by camera, codec and team size. Plot one size and one predictor only when they agree.
stats data using 5 nooutput
if (STATS_records != 6*methods) { exit error sprintf("Expected %d BITPACK cases",6*methods) }
do for [c=1:3] {
    cam = cube_name(c)
    longest_encode[c] = 0
    longest_decode[c] = 0
    do for [m=1:methods] {
        codec = word(codecs,m)
        row = methods*(c-1)+m
        do for [w=1:2] {
            i = 2*(row-1)+w
            team = w==1 ? 1 : 4
            stats data using (strcol(1) eq cam && strcol(2) eq codec && strcol(4) eq "bitpack" && $5==team && strcol(6) eq fp[c] && $7==raw[c] ? (method=strcol(3),bytes=$8,dec=$16,$9) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes<=0) {
                exit error sprintf("Invalid %s / %s / %d measurement",cam,codec,team)
            }
            if (method ne "auto-previous" && method ne "auto-pixell") { exit error "Expected automatic prediction" }
            if (m==1 && w==1) { predictor[c] = method }
            if (predictor[c] ne method) { exit error "Inconsistent predictor for ".cam }
            if (w==1) { payload[row] = bytes }
            if (payload[row]!=bytes) { exit error "Different payload sizes across workers" }
            encode[i] = STATS_min / 1e6
            decode[i] = dec / 1e6
            if (longest_encode[c]<encode[i]) { longest_encode[c]=encode[i] }
            if (longest_decode[c]<decode[i]) { longest_decode[c]=decode[i] }
        }
    }
}
