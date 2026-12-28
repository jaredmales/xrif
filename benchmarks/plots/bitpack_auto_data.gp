# Shared measurements for the BITPACK figures. Times are in milliseconds.
set datafile separator comma
set datafile columnheaders
if (!exists("mean_comparison")) { mean_comparison = 0 }
data = mean_comparison ? "mean.csv" : "bitpack_auto.csv"
load "camera_data.gp"
array cameras[3] = ["PWFS1","PWFS2","Science"]
stats data using 5 nooutput
# The combined suite carries its own nine Rice controls. AUTO-only sweeps use rice.csv.
combined = !mean_comparison && STATS_records==69
if (mean_comparison) {
    codecs = "lz4 lz4 lz4 zstd zstd zstd"
    predictors = "previous pixell mean previous pixell mean"
    array names[6] = ["LZ4   PREVIOUS","LZ4   PIXELL","LZ4   MEAN","Zstd   PREVIOUS","Zstd   PIXELL","Zstd   MEAN"]
} else {
    codecs = "lz4 lz4hc zstd zlib-adaptive hybrid"
    predictors = "auto auto auto auto auto"
    if (combined) {
        codecs = codecs." lz4 zstd zlib-adaptive hybrid jxl"
        predictors = predictors." mean-100 mean-100 mean-100 mean-100 none"
        array names[10] = ["LZ4","LZ4HC","Zstd","Adaptive zlib","Hybrid","LZ4 · MEAN 100","Zstd · MEAN 100",\
                           "zlib-A · MEAN 100","Hybrid · MEAN 100","JPEG XL e1"]
    } else {
        array names[5] = ["LZ4","LZ4HC","Zstd","Adaptive zlib","Hybrid"]
    }
}
methods = words(codecs)
if (STATS_records != 6*methods + (combined ? 9 : 0)) { exit error "Incomplete BITPACK comparison" }
array predictor[3]
array payload[3*methods]
array encode[6*methods]
array decode[6*methods]
array longest_encode[3]
array longest_decode[3]

# Join by camera, codec, predictor and team size. JPEG XL uses the original planes.
matches(actual,expected) = expected eq "auto" ? (actual eq "auto-previous" || actual eq "auto-pixell" || actual eq "auto-mean") : (actual eq expected || (expected eq "mean" && actual eq "mean-0"))
do for [c=1:3] {
    cam = cube_name(c)
    longest_encode[c] = 0
    longest_decode[c] = 0
    do for [m=1:methods] {
        codec = word(codecs,m)
        pred = word(predictors,m)
        packing = codec eq "jxl" ? "none" : "bitpack"
        row = methods*(c-1)+m
        do for [w=1:2] {
            i = 2*(row-1)+w
            team = w==1 ? 1 : 4
            stats data using (strcol(1) eq cam && strcol(2) eq codec && matches(strcol(3),pred) && \
                strcol(4) eq packing && $5==team && strcol(6) eq fp[c] && $7==raw[c] ? \
                (method=strcol(3),bytes=$8,dec=$16,$9) : 1/0) nooutput
            if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes<=0) {
                exit error sprintf("Invalid %s / %s / %s / %d measurement",cam,codec,pred,team)
            }
            if (pred eq "auto") {
                if (m==1 && w==1) { predictor[c] = method }
                if (predictor[c] ne method) { exit error "Inconsistent predictor for ".cam }
            }
            if (w==1) { payload[row] = bytes }
            if (payload[row]!=bytes) { exit error "Different payload sizes across workers" }
            encode[i] = STATS_min / 1e6
            decode[i] = dec / 1e6
            if (longest_encode[c]<encode[i]) { longest_encode[c]=encode[i] }
            if (longest_decode[c]<decode[i]) { longest_decode[c]=decode[i] }
        }
    }
}
