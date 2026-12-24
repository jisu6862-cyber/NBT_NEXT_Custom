sh /w/tools/build-pr73c.sh nbt_cluster_pr73 /w/pr73c/nbt_cluster.cpp /w/pr73c/ref/dsi_client.cpp /w/pr73c/ref/most/client.cpp > /w/out/pr73c-build.log 2>&1
echo build-exit=$?
grep -c warning /w/out/pr73c-build.log
grep -E 'error|NOT IN CAR|NEEDED|nbt_cluster_pr73|all undefined' /w/out/pr73c-build.log | tail -20
