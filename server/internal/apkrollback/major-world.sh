#!/bin/sh
# Read /etc/apk/world. Output installed-only APK operations for the caller
# holding the device update lock. No output on an untranslatable selection.
exec awk '
BEGIN {
    replacement["nanokvm-i2c-tools"]="i2c-tools"
    replacement["nanokvm-openssl"]="nanokvm-openssl3"
    replacement["nanokvm-exfatprogs"]="nanokvm-exfatprogs1"
    replacement["nanokvm-app"]="nanokvm-release"
    for (i=1;i<=4;i++) {
        split("kernel kmod firmware bootloader", board)
        target="nanokvm-" board[i]
        replacement[target "-sg2002"]=target
    }
}
{
    entry=$0; name=entry; sub(/^[!]/,"",name); sub(/[@<>=~].*$/,"",name)
    selected[name]=entry
    if (name in replacement) {
        if (entry!=name && index(entry,name "><")!=1) {
            print "Cannot translate APK world constraint: " entry > "/dev/stderr"; failed=1
        }
        add[replacement[name]]=1; remove[name]=1
    } else if (name ~ /^nanokvm($|-(base|bootloader|exfatprogs1|firmware|kernel|keys|kmod|musl|openssl3|release|tpu|web|zlib)$)/ && index(entry,name "><")==1) {
        add[name]=1
    }
}
END {
    if (failed) exit 1
    args=""
    for (name in add) {
        if (!(name in selected) || index(selected[name],name "><")==1) args=args " " name
    }
    if (args!="") print "add" args
    args=""
    for (name in remove) args=args " " name
    if (args!="") print "del" args
}'
