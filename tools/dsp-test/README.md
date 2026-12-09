# DSP сынақтары (компьютерде)

Прошивкадағы VoiceDsp.h (VAD, қалыпқа келтіру) және WakeDsp.h (шақыру сөзі: MFCC + DTW) Arduino-сыз сыналады.

```
g++ -O2 -std=c++17 -I../../src/EyePet vd_test.cpp -o vd_test && ./vd_test
g++ -O2 -std=c++17 -I../../src/EyePet wk_test.cpp -o wk_test && ./wk_test
```

`wk_test` синтетикалық «сөздермен» (формант синтезі) алгоритмнің механикасын тексереді. Нақты дауыспен дәлдікті бұл өлшемейді: оны платада `wake debug 1` арқылы өлшеу керек.
