# Stock CFITSIO and XRIF method 150. Only the XRIF pair shares a payload size.
array rice_encode[9]
array rice_decode[9]
array rice_bytes[9]
if (exists("rice_file")) {
    stats rice_file using (strcol(2) eq "stock-rice" || strcol(2) eq "xrif-rice" ? $5 : 1/0) nooutput
} else {
    rice_file = "rice.csv"
    stats rice_file using 5 nooutput
}
if (STATS_records!=9) { exit error "Expected nine Rice cases" }
do for [c=1:3] {
    do for [r=1:3] {
        j = 3*(c-1)+r
        series = r==1 ? "stock-rice" : "xrif-rice"
        predictor_name = r==1 ? "adjacent" : "none"
        team = r==3 ? 4 : 1
        stats rice_file using (strcol(1) eq cube_name(c) && strcol(2) eq series && \
            strcol(3) eq predictor_name && strcol(4) eq "none" && $5==team && strcol(6) eq fp[c] && \
            $7==raw[c] ? (bytes=$8,dec=$16,$9) : 1/0) nooutput
        if (!exists("STATS_records") || STATS_records!=1 || STATS_min<=0 || dec<=0 || bytes<=0) {
            exit error sprintf("Invalid %s measurement for %s / %d workers",series,cube_name(c),team)
        }
        rice_bytes[j] = bytes
        rice_encode[j] = STATS_min / 1e6
        rice_decode[j] = dec / 1e6
        if (r==3 && rice_bytes[j]!=rice_bytes[j-1]) { exit error "XRIF Rice worker sizes differ" }
    }
}
undefine rice_file
