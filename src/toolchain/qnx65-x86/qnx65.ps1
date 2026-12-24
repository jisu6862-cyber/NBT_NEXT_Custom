# QNX 6.5 x86 (NBT) 빌드 환경 실행기. 현재 폴더가 /src 로 연결돼요.
#   .\qnx65.ps1 build                      이미지 만들기/갱신
#   .\qnx65.ps1 test                       자가 점검
#   .\qnx65.ps1 g++ -O2 -o prog prog.cpp   프로그램 빌드 (gcc 도 같음)
#   .\qnx65.ps1 g++ -O2 -shared -o libx.so x.cpp
#   .\qnx65.ps1 check prog                 차에서 실행 가능한 파일인지 검사
#   .\qnx65.ps1 run prog                   PC에서 흉내 실행 (차의 QNX 자체를 시험하는 건 아니에요)
#   .\qnx65.ps1 sh                         환경 안의 셸
$img = 'qnx65-x86'; $t = 'i386-pc-nto-qnx6.5.0'
if (-not $args.Count) { Get-Content $MyInvocation.MyCommand.Path -Encoding UTF8 -TotalCount 9; return }
$cmd = $args[0]; $rest = @($args | Select-Object -Skip 1)
$mount = "$((Get-Location).ProviderPath):/src"
switch ($cmd) {
    'build' { docker build -t $img $PSScriptRoot }
    'test'  { docker run --rm $img qnx-selftest }
    'check' { docker run --rm -v $mount $img qnx-check @rest }
    'run'   { docker run --rm -v $mount $img qnx-emu @rest }
    'sh'    { docker run --rm -it -v $mount $img sh }
    { $_ -in 'gcc', 'g++', 'ar', 'nm', 'strip', 'readelf', 'objdump' } { docker run --rm -v $mount $img "$t-$cmd" @rest }
    default { "모르는 명령: $cmd"; exit 2 }
}
exit $LASTEXITCODE