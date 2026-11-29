# Compare installed versions plus APK simulation steps to the signed target list.
FILENAME != "-" { if (/^P:/) name=substr($0,3); if (/^V:/) versions[name]=substr($0,3); next }
/^\([[:space:]]*[0-9]+\/[0-9]+\) / {
    sub(/^\([[:space:]]*[0-9]+\/[0-9]+\)[[:space:]]+/, "")
    name=$2; sub(/@.*$/, "", name); version=$NF; gsub(/[()]/, "", version)
    if ($1=="Purging") delete versions[name]; else versions[name]=version
}
END {
    n=split(targets,rows,"\n")
    for (i=1;i<=n;i++) {
        split(rows[i],p," ")
        if (versions[p[1]]!=p[2]) { print "Unexpected version for " p[1] > "/dev/stderr"; bad=1 }
    }
    exit bad
}
