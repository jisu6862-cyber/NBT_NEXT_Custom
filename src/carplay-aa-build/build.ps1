# valinet 프로그램을 우리 GCC로 빌드해요. 소스는 src\ 폴더를 고치면 돼요.
#   .\build.ps1          빌드 → programs\ 에 결과, programs\build.log 에 기록
#   .\build.ps1 test     빌드하고 시험까지 (가짜 폰·가짜 아이폰, 원본과 비교)
$w = $PSScriptRoot
$cmd = 'python3 /w/build_valinet.py /w/src /w/nbt-aad /w/dl /tmp/out > /tmp/b.txt 2>&1; r=$?; grep -E "failed|built:|stopped" /tmp/b.txt; rm -rf /w/programs; mkdir -p /w/programs; cp /tmp/out/programs/* /tmp/out/build.log /w/programs/; [ $r = 0 ] || { grep -hE "error:|undefined reference" /tmp/b.txt | sort -u | head -30; exit 1; }; qnx-check $(ls -d /w/programs/* | grep -v build.log)'
if ($args[0] -eq 'test') { $cmd += '; sh /w/tests.sh; sh /w/tests-nav/run.sh 2; sh /w/sidebyside.sh' }
docker run --rm -e PYTHONDONTWRITEBYTECODE=1 -v "${w}:/w" qnx65-x86 sh -c $cmd.Replace('"', '\"')
exit $LASTEXITCODE