#!/bin/sh
# run.sh: ms (best of 5 rounds) of JPEG with one object at a time from the new schedule.
cd "$(dirname "$0")" || exit 1
for r in 1 2 3 4 5; do for b in jt-*; do ./$b | awk -v b="$b" '/jpeg/{print b,$2,$3} /results/{print b,"sum",$2$3}'; done; done |
	awk '$2=="sum"{s[$3]=1;next}{k=$1" "$2; if(!(k in m)||$3<m[k])m[k]=$3; n[$1]=1} END{for(b in n)printf "%-20s encode %7.3f %+5.1f%%  decode %7.3f %+5.1f%%\n",b,m[b" encode"],100*(m[b" encode"]/m["jt-old encode"]-1),m[b" decode"],100*(m[b" decode"]/m["jt-old decode"]-1); for(x in s)print "sum",x}' | sort
