// WakeDsp.h - құрылғыдағы жеке сөз тану (шақыру сөзі): MFCC белгілері + DTW салыстыру.
// Пайдаланушы сөзін 5 рет айтып жаттықтырады, интернет пен бұлт модельдері керек емес. Бір адамның дауысына бейімделеді.
// Arduino-ға тәуелсіз: компьютерде сынауға болады.
#pragma once
#include <stdint.h>
#include <string.h>
#include <math.h>

#define WK_FR 400          // 25 мс кадр (16 кГц)
#define WK_HOP 320         // 20 мс қадам
#define WK_NFFT 512
#define WK_MEL 20
#define WK_NC 12           // c1..c12
#define WK_MAXF 60         // ең көбі 1,2 секунд
#define WK_MINF 8          // ең азы 160 мс
#define WK_TPL 5           // үлгілер саны
#define WK_RAW 90          // өңделетін ең көп кадр (1,8 с)

static float wkCos[WK_NFFT / 2], wkSin[WK_NFFT / 2], wkWin[WK_FR];
static int16_t wkMelLo[WK_MEL], wkMelHi[WK_MEL];
static float wkMelW[WK_MEL][40];
static float wkDct[WK_NC][WK_MEL];
static bool wkInited = false;

static inline float wkHz2Mel(float f) { return 2595.0f * log10f(1.0f + f / 700.0f); }
static inline float wkMel2Hz(float m) { return 700.0f * (powf(10.0f, m / 2595.0f) - 1.0f); }
static inline void wkInit() {
  if (wkInited) return;
  for (int i = 0; i < WK_NFFT / 2; i++) { float a = 2.0f * (float)M_PI * i / WK_NFFT; wkCos[i] = cosf(a); wkSin[i] = -sinf(a); }
  for (int i = 0; i < WK_FR; i++) wkWin[i] = 0.54f - 0.46f * cosf(2.0f * (float)M_PI * i / (WK_FR - 1));
  float mlo = wkHz2Mel(100), mhi = wkHz2Mel(7000);
  float pts[WK_MEL + 2];
  for (int i = 0; i < WK_MEL + 2; i++) pts[i] = wkMel2Hz(mlo + (mhi - mlo) * i / (WK_MEL + 1));
  for (int m = 0; m < WK_MEL; m++) {
    int lo = (int)(pts[m] * WK_NFFT / 16000.0f), mid = (int)(pts[m + 1] * WK_NFFT / 16000.0f), hi = (int)(pts[m + 2] * WK_NFFT / 16000.0f);
    if (mid <= lo) mid = lo + 1;
    if (hi <= mid) hi = mid + 1;
    if (hi - lo > 39) hi = lo + 39;
    wkMelLo[m] = (int16_t)lo; wkMelHi[m] = (int16_t)hi;
    for (int k = lo; k < hi; k++) wkMelW[m][k - lo] = k < mid ? (float)(k - lo) / (mid - lo) : (float)(hi - k) / (hi - mid);
  }
  for (int c = 0; c < WK_NC; c++) for (int m = 0; m < WK_MEL; m++) wkDct[c][m] = cosf((float)M_PI * (c + 1) * (m + 0.5f) / WK_MEL);
  wkInited = true;
}
static inline void wkFft(float *re, float *im) {                    // радикс-2, орнында, WK_NFFT нүкте
  const int N = WK_NFFT;
  for (int i = 1, j = 0; i < N; i++) {
    int bit = N >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
  }
  for (int len = 2; len <= N; len <<= 1) {
    int step = N / len;
    for (int i = 0; i < N; i += len) {
      for (int k = 0; k < len / 2; k++) {
        float wr = wkCos[k * step], wi = wkSin[k * step];
        int a = i + k, b = i + k + len / 2;
        float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
        re[b] = re[a] - xr; im[b] = im[a] - xi;
        re[a] += xr; im[a] += xi;
      }
    }
  }
}
// PCM -> белгілер (кадр x WK_NC, int16). Қайтарады: кадр саны; 0 = тым қысқа/тыныш; -1 = тым ұзын.
static inline int wkFeatures(const int16_t *x, int n, int16_t *out) {
  wkInit();
  int nf = n >= WK_FR ? 1 + (n - WK_FR) / WK_HOP : 0;
  if (nf < WK_MINF) return 0;
  static float feat[WK_RAW][WK_NC];
  static float en[WK_RAW];
  if (nf > WK_RAW) nf = WK_RAW;
  static float re[WK_NFFT], im[WK_NFFT];
  float emax = -1e9f;
  for (int f = 0; f < nf; f++) {
    const int16_t *p = x + f * WK_HOP;
    for (int i = 0; i < WK_NFFT; i++) { re[i] = 0; im[i] = 0; }
    for (int i = 0; i < WK_FR; i++) { float s = p[i] - (i ? 0.97f * p[i - 1] : 0.0f); re[i] = s * wkWin[i]; }
    wkFft(re, im);
    float mel[WK_MEL], tot = 0;
    for (int m = 0; m < WK_MEL; m++) {
      float s = 0;
      for (int k = wkMelLo[m]; k < wkMelHi[m]; k++) s += wkMelW[m][k - wkMelLo[m]] * (re[k] * re[k] + im[k] * im[k]);
      tot += s;
      mel[m] = logf(s + 1.0f);
    }
    en[f] = logf(tot + 1.0f);
    if (en[f] > emax) emax = en[f];
    for (int c = 0; c < WK_NC; c++) { float a = 0; for (int m = 0; m < WK_MEL; m++) a += wkDct[c][m] * mel[m]; feat[f][c] = a; }
  }
  int a = 0, b = nf - 1;                                           // жиектегі тыныштықты қиып тастау
  float thr = emax - 5.0f;
  while (a < nf && en[a] < thr) a++;
  while (b > a && en[b] < thr) b--;
  int m = b - a + 1;
  if (m < WK_MINF) return 0;
  if (m > WK_MAXF) return -1;
  float mean[WK_NC] = {0};
  for (int f = a; f <= b; f++) for (int c = 0; c < WK_NC; c++) mean[c] += feat[f][c];
  for (int c = 0; c < WK_NC; c++) mean[c] /= m;
  for (int f = 0; f < m; f++) for (int c = 0; c < WK_NC; c++) {
    float v = (feat[a + f][c] - mean[c]) * 64.0f;                  // орташаны алу (CMN): микрофон/бөлме әсерін азайтады
    out[f * WK_NC + c] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
  }
  return m;
}
// Динамикалық уақыт бұрмалау арақашықтығы (орташа, кадр бойынша)
static inline float wkDtw(const int16_t *A, int na, const int16_t *B, int nb) {
  if (na * 2 < nb || nb * 2 < na) return 1e9f;
  static float prev[WK_MAXF + 1], cur[WK_MAXF + 1];
  const float INF = 1e30f;
  for (int j = 0; j <= nb; j++) prev[j] = INF;
  prev[0] = 0;
  for (int i = 1; i <= na; i++) {
    cur[0] = INF;
    for (int j = 1; j <= nb; j++) {
      float d = 0;
      for (int c = 0; c < WK_NC; c++) { float e = (float)A[(i - 1) * WK_NC + c] - B[(j - 1) * WK_NC + c]; d += e * e; }
      d = sqrtf(d) / 64.0f;
      float best = prev[j - 1];
      if (prev[j] < best) best = prev[j];
      if (cur[j - 1] < best) best = cur[j - 1];
      cur[j] = best + d;
    }
    for (int j = 0; j <= nb; j++) prev[j] = cur[j];
  }
  return prev[nb] / (float)(na + nb);
}
// Үлгілер арасындағы арақашықтықтың медианасы х1,4 = шек (медиана шектен тыс үлгілерге төзімді). tpl: n үлгі, len: кадр саны
static inline float wkAutoThreshold(const int16_t (*tpl)[WK_MAXF * WK_NC], const uint8_t *len, int n) {
  float d[WK_TPL * WK_TPL]; int k = 0;
  for (int i = 0; i < n; i++) for (int j = i + 1; j < n; j++) d[k++] = wkDtw(tpl[i], len[i], tpl[j], len[j]);
  for (int i = 1; i < k; i++) { float x = d[i]; int j = i - 1; while (j >= 0 && d[j] > x) { d[j + 1] = d[j]; j--; } d[j + 1] = x; }
  return k ? d[k / 2] * 1.4f : 0;
}
// Ең ерекше (басқаларынан алыс) үлгінің нөмірі және оның орташа арақашықтығы / медиана қатынасы: жаман жазбаны табу үшін
static inline int wkWorstTemplate(const int16_t (*tpl)[WK_MAXF * WK_NC], const uint8_t *len, int n, float *ratio) {
  float avg[WK_TPL], all = 0;
  for (int i = 0; i < n; i++) { float s = 0; for (int j = 0; j < n; j++) if (j != i) s += wkDtw(tpl[i], len[i], tpl[j], len[j]); avg[i] = s / (n - 1); all += avg[i]; }
  all /= n;
  int w = 0; for (int i = 1; i < n; i++) if (avg[i] > avg[w]) w = i;
  *ratio = all > 0 ? avg[w] / all : 1;
  return w;
}
