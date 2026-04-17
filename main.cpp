#define cimg_use_bmp
#define cimg_use_fileio
#define cimg_display 0
#define _CRT_SECURE_NO_WARNINGS
#include "CImg.h"
#include <iostream>
#include <cmath>
#include <string>
#include <map>
#include <array>
#include <vector>
#include <functional>
#include <limits>
#include <chrono>
#include <queue>
#include <utility>
#include <math.h>
#include <stdio.h>
#include <complex>

using namespace cimg_library;
using std::cerr; using std::cout;
using std::endl; using std::string;

const double PI = std::acos(-1.0);
typedef std::complex<double> Complex;

static inline unsigned char clamp_uc(int v) {
    return v < 0 ? 0 : (v > 255 ? 255 : (unsigned char)v);
}

#include <fstream>
#include <sys/stat.h>

static bool file_exists(const string& path) {
    struct stat buffer;
    return (stat(path.c_str(), &buffer) == 0);
}

static bool load_image(const string& path, CImg<unsigned char>& img) {

    if (!file_exists(path)) {
        cerr << "File does not exist: " << path << endl;
        return false;
    }

    struct stat st;
    if (stat(path.c_str(), &st) == 0) {
        if (st.st_size == 0) {
            cerr << "File is empty: " << path << endl;
            return false;
        }
    }

    try {
        img.assign();
        img.load_bmp(path.c_str());

        if (img.is_empty()) {
            cerr << "Image loaded but is empty" << endl;
            return false;
        }
        return true;
    }
    catch (const cimg_library::CImgIOException& e) {
        cerr << "CImgIOException loading " << path << ": " << e.what() << endl;
    }
    catch (const cimg_library::CImgArgumentException& e) {
        cerr << "CImgArgumentException loading " << path << ": " << e.what() << endl;
    }
    catch (const std::exception& e) {
        cerr << "General exception loading " << path << ": " << e.what() << endl;
    }

    return false;
}

static bool save_image(const string& path, const CImg<unsigned char>& img) {
    try { img.save_bmp(path.c_str()); return true; }
    catch (const cimg_library::CImgIOException& e) {
        cerr << "Save failed: " << path << "\n" << e.what() << endl;
        return false;
    }
}

// prosty wrapper do mierzenia czasu działania dowolnej operacji
template<typename F>
void timed_run(const char* label, F f) {
    auto t1 = std::chrono::high_resolution_clock::now();
    f();
    auto t2 = std::chrono::high_resolution_clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
    cout << "Execution time " << label << ": " << ms << " ms\n";
}

static void op_brightness(CImg<unsigned char>& I, int value) {
    const int ch = I.spectrum();
    cimg_forXY(I, x, y) {
        for (int c = 0; c < ch; ++c) {
            int v = (int)I(x, y, 0, c) + value;
            I(x, y, 0, c) = clamp_uc(v);
        }
    }
}

static void op_contrast(CImg<unsigned char>& I, float percent) {
    const float a = 1.0f + percent / 100.0f;
    const float mid = 128.0f;
    const int ch = I.spectrum();
    cimg_forXY(I, x, y) {
        for (int c = 0; c < ch; ++c) {
            float v  = (float)I(x, y, 0, c);
            float vv = mid + (v - mid) * a;
            I(x, y, 0, c) = clamp_uc((int)std::lround(vv));
        }
    }
}

static void op_negative(CImg<unsigned char>& I) {
    const int ch = I.spectrum();
    cimg_forXY(I, x, y) {
        for (int c = 0; c < ch; ++c) {
            I(x, y, 0, c) = (unsigned char)(255 - I(x, y, 0, c));
        }
    }
}

static void op_vflip(CImg<unsigned char>& I) {
    const int W = I.width(), H = I.height(), D = I.depth(), C = I.spectrum();
    CImg<unsigned char> tempimg(W, H, D, C);
    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {
            tempimg(x, y, 0, c) = I(x, H - 1 - y, 0, c);
        }
    }
    I = tempimg;
}

static void op_hflip(CImg<unsigned char>& I) {
    const int W = I.width(), H = I.height(), D = I.depth(), C = I.spectrum();
    CImg<unsigned char> tempimg(W, H, D, C);
    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {
            tempimg(x, y, 0, c) = I(W - 1 - x, y, 0, c);
        }
    }
    I = tempimg;
}

static void op_dflip(CImg<unsigned char>& I) {
    const int W = I.width(), H = I.height(), D = I.depth(), C = I.spectrum();
    CImg<unsigned char> tempimg(W, H, D, C);
    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {
            tempimg(x, y, 0, c) = I(W - 1 - x, H - 1 - y, 0, c);
        }
    }
    I = tempimg;
}

static void op_median_filter(CImg<unsigned char>& I, unsigned int value){
    CImg<unsigned char> tempimg(I.width(), I.height(), I.depth(), I.spectrum());
    tempimg = I;
    tempimg = tempimg.blur_median(value, 0);
    I = tempimg;
}

static void op_hmean(CImg<unsigned char>& I) {
    const CImg<unsigned char> src = I;
    CImg<unsigned char> dst(I.width(), I.height(), I.depth(), I.spectrum());
    const int ch = I.spectrum();
    cimg_forXY(I, x, y) {
        for (int c = 0; c < ch; ++c) {
            double sumRecip = 0.0;
            int n = 0;
            for (int i = x - 1; i <= x + 1; ++i) {
                for (int j = y - 1; j <= y + 1; ++j) {
                    const double val = (double)src.atXY(i, j, 0, c);
                    if (val > 0.0) {
                        sumRecip += 1.0 / val;
                        ++n;
                    }
                }
            }
            if (n == 0 || sumRecip == 0.0) {
                dst(x, y, 0, c) = src(x, y, 0, c);
            } else {
                double hmean = (double)n / sumRecip;
                if (hmean < 0.0) hmean = 0.0;
                if (hmean > 255.0) hmean = 255.0;
                dst(x, y, 0, c) = (unsigned char)std::lround(hmean);
            }
        }
    }
    I = dst;
}

static void op_mse(CImg<unsigned char> someimg, CImg<unsigned char>& I){
    double out_mse = someimg.MSE(I);
    cout << "Mean-Squared error is: " << out_mse << endl;
}

static void op_psnr(CImg<unsigned char> someimg, CImg<unsigned char>& I){
    double out_psnr = someimg.PSNR(I, 255);
    cout << "Peak Signal-to-Noise Ratio is: " << out_psnr << endl;
}

static double op_pmse(CImg<unsigned char> someimg, CImg<unsigned char>& I) {
    const int W = someimg.width();
    const int H = someimg.height();
    const int C = someimg.spectrum();
    const int Wmin = (W < I.width()   ? W : I.width());
    const int Hmin = (H < I.height()  ? H : I.height());
    const int Cmin = (C < I.spectrum()? C : I.spectrum());
    double sse = 0.0;
    int vmax = 0;
    cimg_forXY(someimg, x, y) {
        if (x >= Wmin || y >= Hmin) continue;
        for (int c = 0; c < Cmin; ++c) {
            const int f = (int)someimg(x, y, 0, c);
            const int g = (int)I      (x, y, 0, c);
            const double e = (double)(f - g);
            sse += e * e;
            if (f > vmax) vmax = f;
        }
    }
    const double N = (double)Wmin * (double)Hmin * (double)Cmin;
    if (N == 0.0 || vmax == 0) {
        cout << "Peak Mean Square Error (PMSE): undefined (empty overlap or max==0)" << endl;
        return 0.0;
    }
    const double mse  = sse / N;
    const double pmse = mse / ((double)vmax * (double)vmax);
    cout << "Peak Mean Square Error (PMSE) is: " << pmse << endl;
    return pmse;
}

static double op_snr(CImg<unsigned char> someimg, CImg<unsigned char>& I) {
    const int W = someimg.width();
    const int H = someimg.height();
    const int C = someimg.spectrum();
    const int Wmin = (W < I.width()    ? W : I.width());
    const int Hmin = (H < I.height()   ? H : I.height());
    const int Cmin = (C < I.spectrum() ? C : I.spectrum());
    double sum_signal2 = 0.0;
    double sum_error2  = 0.0;

    cimg_forXY(someimg, x, y) {
        if (x >= Wmin || y >= Hmin) continue;
        for (int c = 0; c < Cmin; ++c) {
            const double f = (double)someimg(x, y, 0, c);
            const double g = (double)I      (x, y, 0, c);
            sum_signal2 += f * f;
            const double e = f - g;
            sum_error2  += e * e;
        }
    }
    if (sum_error2 == 0.0) {
        cout << "Signal to Noise Ratio (SNR) is: +inf dB (images identical)" << endl;
        return 0.0;
    }
    if (sum_signal2 == 0.0) {
        cout << "Signal to Noise Ratio (SNR): undefined (zero signal power)" << endl;
        return 0.0;
    }

    const double snr = 10.0 * std::log10(sum_signal2 / sum_error2);
    cout << "Signal to Noise Ratio (SNR) is: " << snr << " dB" << endl;
    return snr;
}

static double op_md(CImg<unsigned char> someimg, CImg<unsigned char>& I) {
    const int W = someimg.width();
    const int H = someimg.height();
    const int C = someimg.spectrum();
    const int Wmin = (W < I.width()    ? W : I.width());
    const int Hmin = (H < I.height()   ? H : I.height());
    const int Cmin = (C < I.spectrum() ? C : I.spectrum());
    int maxdiff = 0;
    cimg_forXY(someimg, x, y) {
        if (x >= Wmin || y >= Hmin) continue;
        for (int c = 0; c < Cmin; ++c) {
            const int f = (int)someimg(x, y, 0, c);
            const int g = (int)I      (x, y, 0, c);
            int d = f - g;
            if (d < 0) d = -d;
            if (d > maxdiff) maxdiff = d;
        }
    }
    cout << "Maximum Difference (MD) is: " << maxdiff << endl;
    return (double)maxdiff;
}

static void op_shrink(CImg<unsigned char>& I, int param){
    int newW = std::max(1, I.width() - param);
    int newH = std::max(1, I.height() - param);
    I.resize(newW, newH, -100, I.spectrum(), 3);
}

static void op_enlarge(CImg<unsigned char>& I, int param){
    int newW = std::max(1, I.width() + param);
    int newH = std::max(1, I.height() + param);
    I.resize(newW, newH, -100, I.spectrum(), 3);
}

static std::vector<int> op_histogram_vect(CImg<unsigned char>& I, int bins){
    bins = std::max(1, std::min(256, bins));
    std::vector<int> H(bins, 0);

    const int W = I.width(), Ht = I.height();
    const int C = I.spectrum();
    const bool use_gray = (C >= 3);
    for (int y = 0; y < Ht; ++y){
        for (int x = 0; x < W; ++x){
            int v;
            if (use_gray) {
                int r = I(x,y,0,0), g = I(x,y,0,1), b = I(x,y,0,2);
                v = (int)std::lround(0.299*r + 0.587*g + 0.114*b);
            } else {
                v = I(x,y,0,0);
            }
            v = std::max(0, std::min(255, v));
            int bin = (v * bins) / 256;
            if (bin == bins) bin = bins - 1;
            H[bin]++;
        }
    }
    return H;
}

static void op_histogram(CImg<unsigned char>& I){
    int bins = 256;
    std::vector<int> H = op_histogram_vect(I, bins);

    int max_count = 0;
    for (int count : H){
        if (count > max_count) max_count = count;
    }

    if (max_count == 0) {
        CImg<unsigned char> empty_hist(256, 150, 1, 3, 0);
        I = empty_hist;
        return;
    }

    const int hist_width = 256;
    const int hist_height = 150;
    const int padding = 2;

    CImg<unsigned char> hist_img(hist_width + 2 * padding, hist_height + 2 * padding, 1, 3, 255);

    const int draw_W = hist_width;
    const int draw_H = hist_height;
    const unsigned char graph_color[] = { 100, 100, 100 };

    for (int i = 0; i < bins; ++i) {
        int bar_height = (int)std::lround((double)H[i] * draw_H / max_count);
        if (H[i] > 0 && bar_height == 0) bar_height = 1;
        const int x_start = i + padding;
        const int y_end = draw_H + padding - 1;
        const int y_start = y_end - bar_height;

        hist_img.draw_line(x_start, y_end, x_start, y_start, graph_color);
    }
    I = hist_img;
}

static double op_huniform(CImg<unsigned char>& I, int gmin, int gmax){
    gmin = std::max(0, std::min(255, gmin));
    gmax = std::max(0, std::min(255, gmax));
    if (gmax < gmin) std::swap(gmin, gmax);

    std::vector<int> H = op_histogram_vect(I, 256);
    const int N = I.width() * I.height();
    if (N == 0) return 0.0;

    std::vector<int> CDF(256, 0);
    int run = 0;
    for (int m = 0; m < 256; ++m){ run += H[m]; CDF[m] = run; }

    unsigned char LUT[256];
    for (int m = 0; m < 256; ++m){
        double p = (double)CDF[m] / (double)std::max(1, N);
        double g = gmin + (gmax - gmin) * p;
        if (g < gmin) g = gmin;
        if (g > gmax) g = gmax;
        LUT[m] = (unsigned char)std::lround(g);
    }

    const int C = I.spectrum();
    cimg_forXY(I, x, y){
        for (int c = 0; c < C; ++c){
            unsigned char v = I(x,y,0,c);
            I(x,y,0,c) = LUT[v];
        }
    }
    return 0.0;
}

static double op_cmean(CImg<unsigned char>& I) {
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) {
        cout << "Mean (--cmean): 0\n";
        return 0.0;
    }

    double mean = 0.0;
    for (int m = 0; m < 256; ++m)
        mean += m * (double)H[m];
    mean /= N;

    cout << "Mean (--cmean): " << mean << "\n";
    return mean;
}

static double op_cvariance(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "Variance: 0\n"; return 0.0; }

    double mu = 0.0;
    for (int m = 0; m < 256; ++m) mu += m * (double)H[m];
    mu /= N;

    double m2 = 0.0;
    for (int m = 0; m < 256; ++m){
        const double d = (double)m - mu;
        m2 += d*d * (double)H[m];
    }
    const double var = m2 / N;
    cout << "Variance (--cvariance): " << var << "\n";
    return var;
}

static double op_cstdev(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "Variance: 0\n"; return 0.0; }

    double mu = 0.0;
    for (int m = 0; m < 256; ++m) mu += m * (double)H[m];
    mu /= N;

    double m2 = 0.0;
    for (int m = 0; m < 256; ++m){
        const double d = (double)m - mu;
        m2 += d*d * (double)H[m];
    }
    const double var = m2 / N;
    const double s = (var > 0.0) ? std::sqrt(var) : 0.0;
    cout << "StdDev (--cstdev): " << s << "\n";
    return s;
}

static double op_cvarcoi(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "VarCoef I: 0\n"; return 0.0; }

    double mu = 0.0;
    for (int m=0; m<256; ++m) mu += m * (double)H[m];
    mu /= N;

    double m2 = 0.0;
    for (int m=0; m<256; ++m){
        const double d = (double)m - mu;
        m2 += d*d * (double)H[m];
    }
    const double var = m2 / N;
    const double s = (var > 0.0) ? std::sqrt(var) : 0.0;
    const double vcoi = (mu != 0.0) ? (s / mu) : 0.0;
    cout << "VarCoef I (--cvarcoi): " << vcoi << "\n";
    return vcoi;
}

static double op_casyco(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "Asymmetry: 0\n"; return 0.0; }

    double mu = 0.0;
    for (int m=0; m<256; ++m) mu += m * (double)H[m];
    mu /= N;

    double m2=0.0, m3=0.0;
    for (int m=0; m<256; ++m){
        const double d = (double)m - mu;
        const double hm = (double)H[m];
        m2 += d*d   * hm;
        m3 += d*d*d * hm;
    }
    m2 /= N; m3 /= N;
    const double s = (m2 > 0.0) ? std::sqrt(m2) : 0.0;
    const double skew = (s > 0.0) ? (m3 / (s*s*s)) : 0.0;
    cout << "Asymmetry (--casyco): " << skew << "\n";
    return skew;
}

static double op_casycoo(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "Flattening: 0\n"; return 0.0; }

    double mu = 0.0;
    for (int m=0; m<256; ++m) mu += m * (double)H[m];
    mu /= N;

    double m2=0.0, m4=0.0;
    for (int m=0; m<256; ++m){
        const double d = (double)m - mu;
        const double hm = (double)H[m];
        m2 += d*d       * hm;
        m4 += d*d*d*d   * hm;
    }
    m2 /= N; m4 /= N;
    const double var = m2;
    const double kurt_excess = (var > 0.0) ? (m4 / (var*var) - 3.0) : 0.0;
    cout << "Flattening (--casycoo): " << kurt_excess << "\n";
    return kurt_excess;
}

static double op_cvarcoii(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "VarCoef II: 0\n"; return 0.0; }

    double sumH2 = 0.0;
    for (int m=0; m<256; ++m){
        const double hm = (double)H[m];
        sumH2 += hm * hm;
    }
    const double vcoii = sumH2 / (N*N);
    cout << "VarCoef II (--cvarcoii): " << vcoii << "\n";
    return vcoii;
}

static double op_centropy(CImg<unsigned char>& I){
    std::vector<int> H = op_histogram_vect(I, 256);
    const double N = (double)(I.width() * I.height());
    if (N == 0) { cout << "Entropy: 0\n"; return 0.0; }

    double ent = 0.0;
    for (int m=0; m<256; ++m){
        if (H[m] == 0) continue;
        const double p = (double)H[m] / N;
        ent += - p * (std::log(p) / std::log(2.0));
    }
    cout << "Entropy (--centropy): " << ent << "\n";
    return ent;
}


static void op_sexdetii2(CImg<unsigned char>& I) {
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();

    CImg<unsigned char> dst(W, H, I.depth(), C, 0);

    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {

            int sS  = 0;
            int sSW = 0;
            int sW  = 0;
            int sNW = 0;

            for (int j = y - 1; j <= y + 1; ++j) {
                for (int i = x - 1; i <= x + 1; ++i) {
                    if (i < 0 || i >= W || j < 0 || j >= H) continue;
                    int v = (int)I(i, j, 0, c);


                    int wS = 0;
                    if      (i == x-1 && j == y-1) wS = -1;
                    else if (i == x   && j == y-1) wS =  1;
                    else if (i == x+1 && j == y-1) wS =  1;
                    else if (i == x-1 && j == y  ) wS = -1;
                    else if (i == x   && j == y  ) wS = -2;
                    else if (i == x+1 && j == y  ) wS =  1;
                    else if (i == x-1 && j == y+1) wS = -1;
                    else if (i == x   && j == y+1) wS =  1;
                    else if (i == x+1 && j == y+1) wS =  1;
                    sS += wS * v;


                    int wSW = 0;
                    if      (i == x-1 && j == y-1) wSW =  1;
                    else if (i == x   && j == y-1) wSW =  1;
                    else if (i == x+1 && j == y-1) wSW =  1;
                    else if (i == x-1 && j == y  ) wSW = -1;
                    else if (i == x   && j == y  ) wSW = -2;
                    else if (i == x+1 && j == y  ) wSW =  1;
                    else if (i == x-1 && j == y+1) wSW = -1;
                    else if (i == x   && j == y+1) wSW = -1;
                    else if (i == x+1 && j == y+1) wSW = -1;
                    sSW += wSW * v;


                    int wW = 0;
                    if      (i == x-1 && j == y-1) wW =  1;
                    else if (i == x   && j == y-1) wW =  1;
                    else if (i == x+1 && j == y-1) wW =  1;
                    else if (i == x-1 && j == y  ) wW =  1;
                    else if (i == x   && j == y  ) wW = -2;
                    else if (i == x+1 && j == y  ) wW =  1;
                    else if (i == x-1 && j == y+1) wW = -1;
                    else if (i == x   && j == y+1) wW = -1;
                    else if (i == x+1 && j == y+1) wW = -1;
                    sW += wW * v;


                    int wNW = 0;
                    if      (i == x-1 && j == y-1) wNW =  1;
                    else if (i == x   && j == y-1) wNW =  1;
                    else if (i == x+1 && j == y-1) wNW =  1;
                    else if (i == x-1 && j == y  ) wNW =  1;
                    else if (i == x   && j == y  ) wNW = -2;
                    else if (i == x+1 && j == y  ) wNW = -1;
                    else if (i == x-1 && j == y+1) wNW =  1;
                    else if (i == x   && j == y+1) wNW = -1;
                    else if (i == x+1 && j == y+1) wNW = -1;
                    sNW += wNW * v;
                }
            }

            int m = std::max(std::abs(sS),
                     std::max(std::abs(sSW),
                     std::max(std::abs(sW), std::abs(sNW))));

            int out = m / 4;
            if (out > 255) out = 255;
            if (out < 0)   out = 0;
            dst(x, y, 0, c) = (unsigned char)out;
        }
    }

    I = dst;
}


static void op_sexdetii(CImg<unsigned char>& I) {
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();

    const int kS[9]  = { -1,  1,  1,
                         -1, -2,  1,
                         -1,  1,  1 };

    const int kSW[9] = {  1,  1,  1,
                         -1, -2,  1,
                         -1, -1, -1 };

    const int kW[9]  = {  1,  1,  1,
                          1, -2,  1,
                         -1, -1, -1 };

    const int kNW[9] = {  1,  1,  1,
                          1, -2, -1,
                          1, -1, -1 };

    CImg<unsigned char> dst(W, H, I.depth(), C, 0);

    auto clamp = [&](int v, int lo, int hi){ return v < lo ? lo : (v > hi ? hi : v); };

    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {
            int sS  = 0, sSW = 0, sW = 0, sNW = 0;
            int idx = 0;
            for (int ky = -1; ky <= 1; ++ky) {
                const int yy = clamp(y + ky, 0, H - 1);
                for (int kx = -1; kx <= 1; ++kx, ++idx) {
                    const int xx = clamp(x + kx, 0, W - 1);
                    const int v  = (int)I(xx, yy, 0, c);

                    sS  += kS [idx] * v;
                    sSW += kSW[idx] * v;
                    sW  += kW [idx] * v;
                    sNW += kNW[idx] * v;
                }
            }

            int m = std::max(std::abs(sS),
                     std::max(std::abs(sSW),
                     std::max(std::abs(sW), std::abs(sNW))));

            int out = m / 4;
            if (out > 255) out = 255;
            dst(x, y, 0, c) = (unsigned char)out;
        }
    }

    I = dst;
}

static double op_orosenfeld(CImg<unsigned char>& I, int p) {
    if (p <= 0) return 0.0;

    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();

    CImg<unsigned char> dst(W, H, I.depth(), C, 0);

    cimg_forXY(I, x, y) {
        for (int c = 0; c < C; ++c) {
            int sum_pos_n = 0;
            int sum_neg_n = 0;

            for (int i = 0; i < p; ++i) {
                int xx = x + i;
                if (xx >= 0 && xx < W) sum_pos_n += I(xx, y, 0, c);
            }

            for (int j = 1; j <= p; ++j) {
                int xx = x - j;
                if (xx >= 0 && xx < W) sum_neg_n += I(xx, y, 0, c);
            }

            int val = (sum_pos_n - sum_neg_n) / p;

            int out = val + 128;
            if (out < 0) out = 0;
            if (out > 255) out = 255;

            dst(x, y, 0, c) = (unsigned char)out;
        }
    }

    I = dst;
    return 0.0;
}

CImg<float> SE(3,3);


static void op_dilate(CImg<unsigned char>& I, const CImg<float>& SE) {
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();
    CImg<unsigned char> dst(W, H, I.depth(), C, 0);

    const int SW = SE.width();
    const int SH = SE.height();
    const int SW_half = SW / 2;
    const int SH_half = SH / 2;
    cimg_forXYC(I, x, y, c) {
        unsigned char max_val = 0;
        for (int u = 0; u < SW; ++u) {
            for (int v = 0; v < SH; ++v) {

                if (SE(u, v) > 0.0f) {

                    int ix = x + (u - SW_half);
                    int iy = y + (v - SH_half);

                    if (ix >= 0 && ix < W && iy >= 0 && iy < H) {
                        max_val = std::max(max_val, I(ix, iy, c));
                        if (max_val == 255) {
                            goto end_se_check;
                        }
                    }
                }
            }
        }
        end_se_check:;
        dst(x, y, 0, c) = max_val;
    }
    I = dst;

}

void op_erode(CImg<unsigned char>& I, const CImg<float>& SE) {
    CImg<unsigned char> dst(I.width(), I.height(), I.depth(), I.spectrum(), 0);

    const int SW = SE.width();
    const int SH = SE.height();
    const int SW_half = SW / 2;
    const int SH_half = SH / 2;

    cimg_forXYZC(I, x, y, z, c) {

        unsigned char min_val = 255;
        for (int u = 0; u < SW; ++u) {
            for (int v = 0; v < SH; ++v) {
                if (SE(u, v) > 0.0f) {
                    int ix = x + (u - SW_half);
                    int iy = y + (v - SH_half);

                    if (ix >= 0 && ix < I.width() && iy >= 0 && iy < I.height()) {
                        min_val = std::min(min_val, I(ix, iy, z, c));
                        if (min_val == 0) {
                            goto end_se_check;
                        }
                    } else {
                        min_val = 0;
                        goto end_se_check;
                    }
                }
            }
        }
        end_se_check:;
        dst(x, y, z, c) = min_val;
    }
    I = dst;
}

static void op_complementary(CImg<unsigned char>& I){
	const int W = I.width();
	const int H = I.height();
	const int C = I.spectrum();

	CImg<unsigned char> dst(W, H, I.depth(), C, 0);

	cimg_forXYC(I, x, y, c) {
		dst(x,y,0,c) = 255 - I(x,y,0,c);
	}
	I = dst;
}

static void op_opening(CImg<unsigned char>& I ){
	op_erode(I, SE);
	op_dilate(I, SE);
}

static void op_closing(CImg<unsigned char>& I ){
	op_dilate(I, SE);
	op_erode(I, SE);
}

CImg<float> HB1(3,3);

CImg <float> HB2 (3,3);

static void op_hmt(CImg<unsigned char>& I, const CImg<float>& B1, const CImg<float>& B2) {

    CImg<unsigned char> A_complement = I;
    cimg_forXYZC(I, x, y, z, c) {
        A_complement(x, y, z, c) = 255 - I(x, y, z, c);
    }

    CImg<unsigned char> Erode1 = I;
    op_erode(Erode1, B1);

    CImg<unsigned char> Erode2 = A_complement;
    op_erode(Erode2, B2);

    CImg<unsigned char> dst(I.width(), I.height(), I.depth(), I.spectrum(), 0);

    cimg_forXYZC(I, x, y, z, c) {
        dst(x, y, z, c) = std::min(Erode1(x, y, z, c), Erode2(x, y, z, c));
    }


    I = dst;
}

void op_difference(CImg<unsigned char>& I, CImg<unsigned char>& A){
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();
    CImg<unsigned char> dst(W, H, I.depth(), C, 0);

    cimg_forXYC(I, x, y, c) {
        if (I(x,y,0,c) == 1 && A(x,y,0,c) != 2){
            dst (x,y,0,c) = 1;
        } else {
            dst(x,y,0,c) = 0;
        }
    }
    I = dst;
}

//center down
CImg <float> CDB1 (3,3);

CImg <float> CDB2 (3,3);


//left down
CImg <float> LDB1 (3,3);

CImg <float> LDB2 (3,3);


//left center
CImg <float> LCB1 (3,3);

CImg <float> LCB2 (3,3);


//left up
CImg <float> LUB1 (3,3);

CImg <float> LUB2 (3,3);


//center up
CImg <float> CUB1 (3,3);

CImg <float> CUB2 (3,3);


//right up
CImg <float> RUB1 (3,3);

CImg <float> RUB2 (3,3);


//right center
CImg <float> RCB1 (3,3);

CImg <float> RCB2 (3,3);


//right down
CImg <float> RDB1 (3,3);

CImg <float> RDB2 (3,3);


struct SE_Pair{
	CImg<float> B1;
	CImg<float> B2;

};

static std::vector<SE_Pair> SE_Sequence;

static void op_threshold(CImg<unsigned char>& I, int threshold) {
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();

    cimg_forXYC(I, x, y, c) {
        if (I(x, y, 0, c) >= threshold) {
            I(x, y, 0, c) = 255;
        } else {
            I(x, y, 0, c) = 0;
        }
    }
}

void init_thinning_se() {
    SE_Sequence.clear();
    float b1_masks[8][9] = {
        {0,0,0, 0,1,0, 1,1,1}, // S
        {0,0,0, 1,1,0, 1,1,0}, // SW
        {1,0,0, 1,1,0, 1,0,0}, // W
        {1,1,0, 1,1,0, 0,0,0}, // NW
        {1,1,1, 0,1,0, 0,0,0}, // N
        {0,1,1, 0,1,1, 0,0,0}, // NE
        {0,0,1, 0,1,1, 0,0,1}, // E
        {0,0,0, 0,1,1, 0,1,1}  // SE
    };

    float b2_masks[8][9] = {
        {1,1,1, 0,0,0, 0,0,0}, // S
        {0,1,1, 0,0,1, 0,0,0}, // SW
        {0,0,1, 0,0,1, 0,0,1}, // W
        {0,0,0, 0,0,1, 0,1,1}, // NW
        {0,0,0, 0,0,0, 1,1,1}, // N
        {1,1,0, 1,0,0, 0,0,0}, // NE
        {1,0,0, 1,0,0, 1,0,0}, // E
        {1,1,0, 1,0,0, 0,0,0}  // SE
    };

    for(int i=0; i<8; ++i) {
        CImg<float> B1(3,3), B2(3,3);
        for(int j=0; j<9; ++j) {
            B1[j] = b1_masks[i][j];
            B2[j] = b2_masks[i][j];
        }
        SE_Sequence.push_back({B1, B2});
    }
}


static void op_thinning(CImg<unsigned char>& I) {
    if (I.spectrum() > 1) I.RGBtoYCbCr().channel(0);
    op_threshold(I, 128);
    if(SE_Sequence.empty()) init_thinning_se();
    bool global_changed = true;
    while (global_changed) {
        global_changed = false;
        for (int k = 0; k < 8; k++) {
            const CImg<float>& B1 = SE_Sequence[k].B1;
            const CImg<float>& B2 = SE_Sequence[k].B2;
            CImg<unsigned char> hits(I.width(), I.height(), 1, 1, 0);
            bool element_changed = false;
            cimg_forXY(I, x, y) {
                bool match = true;
                for (int my = 0; my < 3; my++) {
                    for (int mx = 0; mx < 3; mx++) {
                        int ix = x + mx - 1;
                        int iy = y + my - 1;
                        unsigned char val = (ix >= 0 && iy >= 0 && ix < I.width() && iy < I.height()) ? I(ix, iy) : 0;
                        if (B1(mx, my) == 1.0f && val != 255) { match = false; break; }
                        if (B2(mx, my) == 1.0f && val != 0)   { match = false; break; }
                    }
                    if (!match) break;
                }
                if (match) {
                    hits(x, y) = 255;
                    element_changed = true;
                }
            }
            if (element_changed) {
                cimg_forXY(I, x, y) {
                    if (hits(x, y) == 255) I(x, y) = 0;
                }
                global_changed = true;
            }
        }
    }
}

void op_reggrow(CImg <unsigned char>& I, int threshold) {
    const int W = I.width();
    const int H = I.height();
    const int C = I.spectrum();

    CImg<unsigned char> dst(W, H, I.depth(), C, 0);
    CImg<bool> visited(W, H, 1, 1, false);

    const int channel = 0;
    int seed_x = 50;
    int seed_y = 50;

    int seed_value = I(seed_x, seed_y, 0, channel);

    std::queue<std::pair<int, int>> grow_queue;

    grow_queue.push({seed_x, seed_y});
    visited(seed_x, seed_y) = true;
    dst(seed_x, seed_y, 0, channel) = 255;

    int dx[] = {-1, 0, 1, -1, 1, -1, 0, 1};
    int dy[] = {-1, -1, -1, 0, 0, 1, 1, 1};

    while (!grow_queue.empty()) {
        std::pair<int, int> current = grow_queue.front();
        grow_queue.pop();
        int cx = current.first;
        int cy = current.second;

        for (int i = 0; i < 8; ++i) {
            int nx = cx + dx[i];
            int ny = cy + dy[i];

            if (nx >= 0 && nx < W && ny >= 0 && ny < H && !visited(nx, ny)) {
                visited(nx, ny) = true;
                int neighbor_val = I(nx, ny, 0, channel);

                if (std::abs(neighbor_val - seed_value) <= threshold) {
                    dst(nx, ny, 0, channel) = 255;
                    grow_queue.push({nx, ny});
                }
            }
        }
    }

    if (C > 1) {
        cimg_forXYZ(dst, x, y, z) {
            if (dst(x, y, z, channel) == 255) {
                 dst(x, y, z, 0) = 255;
                 dst(x, y, z, 1) = 255;
                 dst(x, y, z, 2) = 255;
            }
        }
    }

    I = dst;
}

bool is_homogeneous(const CImg<unsigned char>& I, int x0, int y0, int x1, int y1, int threshold) {
	unsigned char min_val = 255;
    unsigned char max_val = 0;
	for (int x = x0; x < x1; ++x) {
        for (int y = y0; y < y1; ++y) {
			unsigned char val = I(x, y, 0, 0);
            min_val = std::min(min_val, val);
            max_val = std::max(max_val, val);
        }
    }
	return (max_val - min_val) <= threshold;
}

void split_recursive(CImg<unsigned char>& I, CImg<unsigned char>& img,
                              int x0, int y0, int x1, int y1, int threshold, int min_size) {
	const int W = I.width();
	const int H = I.height();
	const int C = I.spectrum();

	CImg<unsigned char> dst(W, H, I.depth(), C, 0);
    int width = x1 - x0;
    int height = y1 - y0;
	if (width <= min_size || height <= min_size || is_homogeneous(I, x0, y0, x1, y1, threshold)) {
	unsigned char region_color = (unsigned char)(std::rand() % 150 + 50);
	for (int x = x0; x < x1; ++x) {
            for (int y = y0; y < y1; ++y) {
				dst(x, y, 0, 0) = region_color;
                dst(x, y, 0, 1) = region_color;
                dst(x, y, 0, 2) = region_color;
			}
	}
	return;
	}
	int cx = x0 + width / 2;
    int cy = y0 + height / 2;
	if (width % 2 != 0 || height % 2 != 0) {
        return;
    }
	split_recursive(I, dst, x0, y0, cx, cy, threshold, min_size);
	split_recursive(I, dst, cx, y0, x1, cy, threshold, min_size);
	split_recursive(I, dst, x0, cy, cx, x1, threshold, min_size);
	split_recursive(I, dst, cx, cy, x1, y1, threshold, min_size);
}


void regsplit(CImg <unsigned char>& I, int threshold, int min_size = 8){
	if (I.spectrum() < 3) {
		I.resize(-100, -100, -100, 3, 2);
	}
	CImg<unsigned char> dst(I.width(), I.height(), 1, 3, 0);
	std::srand(std::time(0));
	split_recursive(I, dst, 0, 0, I.width(), I.height(), threshold, min_size);
	I = dst;
}

CImg<int> get_unique_labels(const CImg<unsigned char>& I) {
    CImg<int> labels(I.width(), I.height(), 1, 1, 0);
	std::map<unsigned char, int> color_to_id;
    int next_id = 1;
	cimg_forXY(I, x, y) {
        unsigned char color = I(x, y, 0, 0);
        if (color_to_id.find(color) == color_to_id.end()) {
            color_to_id[color] = next_id++;
        }
        labels(x, y) = color_to_id[color];
    }
    return labels;
}

void op_regmerge(CImg <unsigned char>& I, int merge_threshold){
	CImg<int> labels = get_unique_labels(I);

    bool merged_happened = true;

    while (merged_happened) {
        merged_happened = false;
		std::map<int, double> region_means;
        std::map<int, int> region_counts;
		cimg_forXY(I, x, y) {
            int id = labels(x, y);
            region_means[id] += I(x, y, 0, 0);
            region_counts[id]++;
        }
		for (auto const& [id, sum] : region_means) {
            region_means[id] /= region_counts[id];
        }
		int best_A = -1, best_B = -1;
        double min_diff = merge_threshold + 1.0;
		cimg_forXY(I, x, y) {
            int id_A = labels(x, y);
            int dx[] = {1, 0};
            int dy[] = {0, 1};
            for (int i = 0; i < 2; ++i) {
                int nx = x + dx[i];
                int ny = y + dy[i];
                if (nx < I.width() && ny < I.height()) {
                    int id_B = labels(nx, ny);
                    if (id_A != id_B) {
                        double diff = std::abs(region_means[id_A] - region_means[id_B]);
                        if (diff < min_diff && diff <= merge_threshold) {
                            min_diff = diff;
                            best_A = id_A;
                            best_B = id_B;
                        }
                    }
                }
            }
            if (min_diff == 0) break;
        }
		if (best_A != -1) {
            cimg_forXY(I, x, y) {
                if (labels(x, y) == best_B) {
                    labels(x, y) = best_A;
                }
            }
            merged_happened = true;
        }
    }
std::map<int, bool> unique_labels;
    cimg_forXY(I, x, y) {
        unique_labels[labels(x, y)] = true;
    }
    int total_regions = unique_labels.size();

    CImg<unsigned char> gray_output(I.width(), I.height(), 1, 1, 0);

    std::map<int, unsigned char> label_to_gray;
    int current_label_index = 0;

    for (auto const& [label_id, _] : unique_labels) {
        unsigned char shade = (unsigned char)((current_label_index * 255) / total_regions);
        label_to_gray[label_id] = shade;
        current_label_index++;
    }

    cimg_forXY(I, x, y) {
        int id = labels(x, y);
        gray_output(x, y, 0, 0) = label_to_gray[id];
    }

    I = gray_output;
}


static std::vector<Complex> dft(const std::vector <Complex>& x, bool inverse = false){
size_t N = x.size();
std::vector <Complex> out(N);

double angle_sign = inverse ? 1.0 : -1.0;

for (size_t k = 0; k < N; ++k){
	Complex sum(0,0);
	for (size_t n = 0; n < N; ++n){
		double angle = angle_sign * 2.0 * PI * k * n / N;
		sum += x[n] * std::polar (1.0, angle);
	}
	out[k] = inverse ? (sum / (double)N) : sum;
}
return out;
}

static void bit_reversal(std::vector<Complex>& a){
	int n = a.size();
	for (int i = 1, j = 0; i < n; i++){
		int bit = n >> 1;
		for (; j & bit; bit >>=1) j ^= bit;
		j ^= bit;
		if (i < j) std::swap(a[i], a[j]);
	}

}


void fft_dit(std::vector <Complex> & a, bool invert){
	int n = a.size();
	bit_reversal(a);

	for (int len = 2; len <= n; len <<= 1){
		double ang = 2 * PI / len * (invert ? -1: 1);
		Complex wlen(std::cos(ang), std::sin(ang));
		for (int i =0; i < n; i += len){
			Complex w(1);
			for (int j = 0; j < len / 2; j++){
				Complex u = a[i + j], v = a [i + j + len/2] * w;
				a [i+j] = u + v;
				a [i + j + len/2] = u - v;
				w *= wlen;
			}
		}
	}
	if (invert) {
		for (Complex& x : a) x /= n;
	}
}

/*void test_fft(std::vector <Complex> & a, bool invert){
	int n = a.size();
	bit_reversal(a);
	
	for (int len = 0, len < n/2; len++){
		for (int l = 9, l < n; l++){
			
		}
	}
}*/

enum class FFTMode { DIT = 1, DIF = 2 };


static void fft_dif(std::vector<Complex>& a, bool invert) {
    const int n = (int)a.size();

    for (int len = n; len >= 2; len >>= 1) {

        double ang = 2.0 * PI / len * (invert ? -1.0 : 1.0);
        Complex wlen(std::cos(ang), std::sin(ang));

        for (int i = 0; i < n; i += len) {
            Complex w(1.0, 0.0);
            for (int j = 0; j < len / 2; ++j) {
                Complex u = a[i + j];
                Complex v = a[i + j + len / 2];

                a[i + j] = u + v;
                a[i + j + len / 2] = (u - v) * w;
                w *= wlen;
            }
        }
    }


    bit_reversal(a);

    if (invert) {
        for (Complex& x : a) x /= (double)n;
    }
}

static void fft_1d(std::vector<Complex>& a, bool invert, FFTMode mode) {
    if (mode == FFTMode::DIT) fft_dit(a, invert);
    else                      fft_dif(a, invert);
}


static int nextPow2(int v){
    int p = 1;
    while (p < v) p <<= 1;
    return p;
}

static std::vector<std::vector<Complex>>
img_to_complex2d(const CImg<unsigned char>& I, int& Wp, int& Hp){
    const int W0 = I.width();
    const int H0 = I.height();
    Wp = nextPow2(W0);
    Hp = nextPow2(H0);

    std::vector<std::vector<Complex>> data(Hp, std::vector<Complex>(Wp, Complex(0,0)));

    const int C = I.spectrum();
    for (int y = 0; y < H0; ++y){
        for (int x = 0; x < W0; ++x){
            double intensity;
            if (C >= 3){
                intensity = 0.299*I(x,y,0,0) + 0.587*I(x,y,0,1) + 0.114*I(x,y,0,2);
            } else {
                intensity = I(x,y,0,0);
            }
            data[y][x] = Complex(intensity, 0);
        }
    }
    return data;
}

static void fft2d(std::vector<std::vector<Complex>>& data, bool invert, FFTMode mode){
    const int H = (int)data.size();
    const int W = (int)data[0].size();

    for (int y = 0; y < H; ++y) fft_1d(data[y], invert, mode);

    for (int x = 0; x < W; ++x){
        std::vector<Complex> col(H);
        for (int y = 0; y < H; ++y) col[y] = data[y][x];
        fft_1d(col, invert, mode);
        for (int y = 0; y < H; ++y) data[y][x] = col[y];
    }
}


static void fftshift2d(std::vector<std::vector<Complex>>& data){
    const int H = (int)data.size();
    const int W = (int)data[0].size();
    const int h2 = H/2;
    const int w2 = W/2;

    for (int y = 0; y < h2; ++y){
        for (int x = 0; x < w2; ++x){
            std::swap(data[y][x],       data[y+h2][x+w2]);
            std::swap(data[y+h2][x],    data[y][x+w2]);
        }
    }
}

static void complex2d_to_image(CImg<unsigned char>& I,
                               const std::vector<std::vector<Complex>>& data,
                               int outW, int outH)
{
    CImg<unsigned char> out(outW, outH, 1, 1, 0);

    for (int y = 0; y < outH; ++y){
        for (int x = 0; x < outW; ++x){
            double v = data[y][x].real();          // wynik IFFT
            int iv = (int)std::lround(v);
            out(x,y) = clamp_uc(iv);               // bez normalize()
        }
    }
    I = out;
}

static void dft2d(std::vector<std::vector<Complex>>& data, bool invert){
	const int H = (int)data.size();
	if(H==0) return;
	const int W = (int)data[0].size();
	
	for (int y = 0; y < H; ++y){
		data[y] = dft(data[y], invert);
	}
	for (int x = 0; x < W; ++x){
		std::vector<Complex> col(H);
		for (int y = 0; y < H; ++y){
		col[y] = data[y][x];
	}
	std::vector<Complex> col_transformed = dft(col, invert);
	for (int y = 0; y < H; ++y) {
            data[y][x] = col_transformed[y];
    }
	}
}

static void op_dft(CImg<unsigned char>& I){
    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    dft2d(data, false);
    fftshift2d(data);

    CImg<unsigned char> result(I.width(), I.height(), 1, 1, 0);

    for (int y = 0; y < I.height(); ++y){
        for (int x = 0; x < I.width(); ++x){
            double mag = std::abs(data[y][x]);
            double scaled = 20.0 * std::log10(1.0 + mag);
            result(x,y,0,0) = clamp_uc((int)std::lround(scaled));
        }
    }

    result.normalize(0,255);
    I = result;
}



static void op_fourier_fast(CImg<unsigned char>& I, FFTMode mode){
    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, mode);
    fftshift2d(data);

    CImg<unsigned char> result(I.width(), I.height(), 1, 1, 0);

    for (int y = 0; y < I.height(); ++y){
        for (int x = 0; x < I.width(); ++x){
            double mag = std::abs(data[y][x]);
            double scaled = 20.0 * std::log10(1.0 + mag);
            result(x,y,0,0) = clamp_uc((int)std::lround(scaled));
        }
    }

    result.normalize(0,255);
    I = result;
}

void op_lowpass(CImg <unsigned char>& I, int thr){
    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, FFTMode::DIT);
    fftshift2d(data);

    int cx = Wp/2, cy = Hp/2;
    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double d = std::hypot(x - cx, y - cy);
            if (d > thr) data[y][x] = 0;
        }
    }

    fftshift2d(data);
    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}


void op_bandpass(CImg <unsigned char>& I, int lthr, int hthr){
    if (hthr < lthr) std::swap(lthr, hthr);

    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, FFTMode::DIT);
    fftshift2d(data);

    int cx = Wp/2, cy = Hp/2;
    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double d = std::hypot(x - cx, y - cy);
            if (d < lthr || d > hthr) data[y][x] = 0;
        }
    }

    fftshift2d(data);
    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}


void op_bandreject(CImg <unsigned char>& I, int lthr, int hthr){
    if (hthr < lthr) std::swap(lthr, hthr);

    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, FFTMode::DIT);
    fftshift2d(data);

    int cx = Wp/2, cy = Hp/2;
    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double d = std::hypot(x - cx, y - cy);
            if (d >= lthr && d <= hthr) data[y][x] = 0;
        }
    }

    fftshift2d(data);
    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}


void op_phase_modification(CImg<unsigned char>& I, double l, double k){
    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, FFTMode::DIT);

    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double phi = 2.0*PI*(l*(double)x/(double)Wp + k*(double)y/(double)Hp);

            double c = std::cos(phi);
            double s = std::sin(phi);

            double re = data[y][x].real();
            double im = data[y][x].imag();

            data[y][x] = Complex(re*c - im*s, re*s + im*c);
        }
    }

    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}


void op_highpass(CImg <unsigned char>& I, int thr){
    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    fft2d(data, false, FFTMode::DIT);
    fftshift2d(data);

    int cx = Wp/2, cy = Hp/2;
    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double d = std::hypot(x - cx, y - cy);
            if (d <= thr && d != 0) data[y][x] = 0;
        }
    }

    fftshift2d(data);
    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}
void op_highpass_dir(CImg <unsigned char>& I, const string& mask_path){
    CImg<unsigned char> M;
    if (!load_image(mask_path, M)) return;

    if (M.spectrum() > 1) M = M.get_channel(0);

    int Wp, Hp;
    auto data = img_to_complex2d(I, Wp, Hp);

    M.resize(Wp, Hp, 1, 1, 5);

    fft2d(data, false, FFTMode::DIT);
    fftshift2d(data);

    for (int y = 0; y < Hp; ++y){
        for (int x = 0; x < Wp; ++x){
            double m = M(x,y,0,0) / 255.0;
            data[y][x] *= m;
        }
    }

    fftshift2d(data);
    fft2d(data, true, FFTMode::DIT);

    complex2d_to_image(I, data, I.width(), I.height());
}



static void print_help() {
    cout <<
R"(Usage:
  main.exe --brightness       --in=path.bmp --out=out.bmp --value=INT
  main.exe --contrast         --in=path.bmp --out=out.bmp --percent=FLOAT
  main.exe --negative         --in=path.bmp --out=out.bmp
  main.exe --hflip            --in=path.bmp --out=out.bmp
  main.exe --vflip            --in=path.bmp --out=out.bmp
  main.exe --dflip            --in=path.bmp --out=out.bmp
  main.exe --shrink           --in=path.bmp --out=out.bmp --value=INT
  main.exe --enlarge          --in=path.bmp --out=out.bmp --value=INT
  main.exe --median           --in=path.bmp --out=out.bmp --value=UNSIGNED INT
  main.exe --hmean            --in=path.bmp --out=out.bmp
  main.exe --mse              --in=path.bmp --in=path_other.bmp
  main.exe --pmse             --in=path.bmp --in=path_other.bmp
  main.exe --snr              --in=path.bmp --in=path_other.bmp
  main.exe --psnr             --in=path.bmp --in=path_other.bmp
  main.exe --md               --in=path.bmp --in=path_other.bmp
  main.exe --histogram        --in=path.bmp --out=out.bmp
  main.exe --huniform         --in=path.bmp --out=out.bmp --gmin=INT --gmax=INT
  main.exe --cmean            --in=path.bmp
  main.exe --cvariance        --in=path.bmp
  main.exe --cstdev           --in=path.bmp
  main.exe --cvarcoi          --in=path.bmp
  main.exe --casyco           --in=path.bmp
  main.exe --casycoo          --in=path.bmp
  main.exe --cvarcoii         --in=path.bmp
  main.exe --centropy         --in=path.bmp
  main.exe --sexdetii         --in=path.bmp --out=out.bmp
  main.exe --sexdetii2   	  --in=path.bmp --out=out.bmp
  main.exe --orosenfeld       --in=path.bmp --out=out.bmp --p=INT (1,2,4,8,16...)
  main.exe --erosion          --in=path.bmp --out=out.bmp
  main.exe --dilation         --in=path.bmp --out=out.bmp
  main.exe --opening          --in=path.bmp --out=out.bmp
  main.exe --closing          --in=path.bmp --out=out.bmp
  main.exe --hmt          	  --in=path.bmp --out=out.bmp
  main.exe --thinning         --in=path.bmp --out=out.bmp
  main.exe --growing          --in=path.bmp --out=out.bmp --threshold=INT
  main.exe --merging          --in=path.bmp --out=out.bmp --merge_threshold=INT
  main.exe --dft              --in=path.bmp --out=out.bmp
  main.exe --fft_t1           --in=path.bmp --out=out.bmp   (T1: DIT)
  main.exe --lowpass          --in=path.bmp --out=out.bmp --threshold=INT
  main.exe --highpass         --in=path.bmp --out=out.bmp --threshold=INT
  main.exe --bandpass         --in=path.bmp --out=out.bmp --lthreshold=INT --hthreshold=INT
  main.exe --bandreject       --in=path.bmp --out=out.bmp --lthreshold=INT --hthreshold=INT
  main.exe --highpassdir      --in=path.bmp --out=out.bmp --mask=mask.bmp
  main.exe --phase            --in=path.bmp --out=out.bmp --l=FLOAT --k=FLOAT




Arguments:
  --in=...       input BMP path
  --out=...      output BMP path
  --value=INT    brightness offset (e.g. 20 or -30)
  --percent=F    contrast percent (e.g. 30 or -25)
  --gmin=INT     minimum brightness of the output image (from 0 to 255)
  --gmax=INT     maximum brightness of the output image (from 0 to 255)

Notes:
  - Only BMP is written (CImg for I/O only; math is self-implemented).
)";
}

static std::map<string,string> parse_kv(int argc, char* argv[], int start) {
    std::map<string,string> kv;
    for (int i = start; i < argc; ++i) {
        string t = argv[i];
        size_t eq = t.find('=');
        if (t.rfind("--", 0) == 0 && eq != string::npos) {
            size_t p = 0;
            while (p < t.size() && t[p] == '-') ++p;
            string key = t.substr(p, eq - p);
            string val = t.substr(eq + 1);
            if (key == "in") {
                if (kv.find("in") == kv.end()) kv["in"] = val;
                else kv["in2"] = val;
            } else {
                kv[key] = val;
            }
        } else if (t.rfind("--", 0) == 0 && eq == string::npos) {
            size_t p = 0;
            while (p < t.size() && t[p] == '-') ++p;
            string key = t.substr(p);
            kv[key] = "1";
        }
    }
    return kv;
}

int main(int argc, char* argv[]) {
	
	SE(0,0) = 1.0f; SE (1,0) = 1.0f; SE(2, 0) = 1.0f;
	SE(0,1) = 1.0f; SE (1,1) = 1.0f; SE(2, 1) = 1.0f;
	SE(0,2) = 1.0f; SE (1,2) = 1.0f; SE(2, 2) = 1.0f;

	HB1(0,0) = 1.0f; HB1 (1,0) = 1.0f; HB1(2, 0) = 0.0f;
	HB1(0,1) = 0.0f; HB1 (1,1) = 1.0f; HB1(2, 1) = 0.0f;
	HB1(0,2) = 0.0f; HB1 (1,2) = 1.0f; HB1(2, 2) = 0.0f;

	HB2(0,0) = 0.0f; HB2(1,0) = 0.0f; HB2(2, 0) = 1.0f;
	HB2(0,1) = 1.0f; HB2 (1,1) = 0.0f; HB2(2, 1) = 1.0f;
	HB2(0,2) = 1.0f; HB2 (1,2) = 0.0f; HB2(2, 2) = 1.0f;

    if (argc == 1 || string(argv[1]) == "--help") {
        print_help();
        return 0;
    }

    string command = argv[1];
    auto kv = parse_kv(argc, argv, 2);

    auto need = [&](const char* key)->string{
        auto it = kv.find(key);
        if (it == kv.end()) {
            cerr << "Missing --" << key << "\n";
            std::exit(1);
        }
        return it->second;
    };

    bool is_metric =
        (command == "--mse")  || (command == "--psnr") ||
        (command == "--pmse") || (command == "--snr")  ||
        (command == "--md");

    if (is_metric) {
        CImg<unsigned char> A, B;
        if (!load_image(need("in"), A)) return 2;
        if (kv.find("in2") == kv.end()) {
            if (kv.find("in_other") != kv.end()) kv["in2"] = kv["in_other"];
            else if (kv.find("path_other") != kv.end()) kv["in2"] = kv["path_other"];
        }
        if (!load_image(need("in2"), B)) return 2;

        if (command == "--mse")      { timed_run("--mse",      [&]{ op_mse(A, B);  }); return 0; }
        else if (command == "--psnr"){ timed_run("--psnr",     [&]{ op_psnr(A, B); }); return 0; }
        else if (command == "--pmse"){ timed_run("--pmse",     [&]{ op_pmse(A, B); }); return 0; }
        else if (command == "--snr") { timed_run("--snr",      [&]{ op_snr(A, B);  }); return 0; }
        else if (command == "--md")  { timed_run("--md",       [&]{ op_md(A, B);   }); return 0; }
    }

    CImg<unsigned char> img;
    if (!load_image(need("in"), img)) return 2;

    if (command == "--brightness") {
        int value = std::stoi(need("value"));
        timed_run("--brightness", [&]{ op_brightness(img, value); });
    } else if (command == "--contrast") {
        float percent = std::stof(need("percent"));
        timed_run("--contrast",  [&]{ op_contrast(img, percent); });
    } else if (command == "--negative") {
        timed_run("--negative",  [&]{ op_negative(img); });
    } else if (command == "--hflip"){
        timed_run("--hflip",     [&]{ op_hflip(img); });
    } else if (command == "--vflip"){
        timed_run("--vflip",     [&]{ op_vflip(img); });
    } else if (command == "--dflip"){
        timed_run("--dflip",     [&]{ op_dflip(img); });
    } else if (command == "--shrink"){
        int value = std::stoi(need("value"));
        timed_run("--shrink",    [&]{ op_shrink(img, value); });
    } else if (command == "--enlarge"){
        int value = std::stoi(need("value"));
        timed_run("--enlarge",   [&]{ op_enlarge(img, value); });
    } else if (command == "--median"){
        int value = std::stoi(need("value"));
        timed_run("--median",    [&]{ op_median_filter(img, value); });
    } else if (command == "--hmean"){
        timed_run("--hmean",     [&]{ op_hmean(img); });
    } else if (command == "--histogram"){
        timed_run("--histogram", [&]{ op_histogram(img); });
    } else if (command == "--huniform"){
        int gmin = std::stoi(need("gmin"));
        int gmax = std::stoi(need("gmax"));
        timed_run("--huniform",  [&]{ op_huniform(img, gmin, gmax); });
    } else if (command == "--cmean"){
        timed_run("--cmean",     [&]{ op_cmean(img); });
    } else if (command == "--cvariance"){
        timed_run("--cvariance", [&]{ op_cvariance(img); });
    } else if (command == "--cstdev"){
        timed_run("--cstdev",    [&]{ op_cstdev(img); });
    } else if (command == "--cvarcoi"){
        timed_run("--cvarcoi",   [&]{ op_cvarcoi(img); });
    } else if (command == "--casyco"){
        timed_run("--casyco",    [&]{ op_casyco(img); });
    } else if (command == "--casycoo"){
        timed_run("--casycoo",   [&]{ op_casycoo(img); });
    } else if (command == "--cvarcoii"){
        timed_run("--cvarcoii",  [&]{ op_cvarcoii(img); });
    } else if (command == "--centropy"){
        timed_run("--centropy",  [&]{ op_centropy(img); });
    } else if (command == "--sexdetii"){
        timed_run("--sexdetii",  [&]{ op_sexdetii(img); });
    } else if (command == "--sexdetii2"){
        timed_run("--sexdetii2", [&]{ op_sexdetii2(img); });
    } else if (command == "--orosenfeld"){
        int p = std::stoi(need("p"));
        timed_run("--orosenfeld", [&]{ op_orosenfeld(img, p); });
    } else if (command == "--erosion"){
        timed_run("--erosion", [&]{ op_erode(img, SE); });
    } else if (command == "--dilation"){
        timed_run("--dilation", [&]{ op_dilate(img, SE); });
    } else if (command == "--opening"){
        timed_run("--opening", [&]{ op_opening(img); });
    } else if (command == "--closing"){
        timed_run("--closing", [&]{ op_closing(img); });
    } else if (command == "--hmt"){
        timed_run("--hmt", [&]{ op_hmt(img, HB1, HB2); });
    } else if (command == "--thinning"){
        timed_run("--thinning", [&]{ op_thinning(img); });
    }
	else if (command == "--growing"){
		int threshold = std::stoi(need("threshold"));
        timed_run("--growing", [&]{ op_reggrow(img, threshold); });
    }
	else if (command == "--merging"){
		int merge_threshold = std::stoi(need("merge_threshold"));
        timed_run("--merging", [&]{ op_regmerge(img, merge_threshold); });
    }
	else if (command == "--fft" || command == "--fft_t1") {
		timed_run("--fft_t1", [&]{ op_fourier_fast(img, FFTMode::DIT); });
	}
	else if (command == "--dft") {
		timed_run("--dft", [&]{ op_dft(img); });
	}
	else if (command == "--fft_t2") {
		timed_run("--fft_t2", [&]{ op_fourier_fast(img, FFTMode::DIF); });
	}

	else if (command == "--lowpass") {
        int threshold = std::stoi(need("threshold"));
        timed_run("--lowpass",  [&]{ op_lowpass(img, threshold); });
	}
	else if (command == "--highpass") {
        int threshold = std::stoi(need("threshold"));
        timed_run("--highpass",  [&]{ op_highpass(img, threshold); });
	}
	else if (command == "--bandpass") {
        int lthreshold = std::stoi(need("lthreshold"));
		int hthreshold = std::stoi(need("hthreshold"));
        timed_run("--bandpass",  [&]{ op_bandpass(img, lthreshold, hthreshold); });
	}
	else if (command == "--bandreject") {
        int lthreshold = std::stoi(need("lthreshold"));
		int hthreshold = std::stoi(need("hthreshold"));
        timed_run("--bandreject",  [&]{ op_bandreject(img, lthreshold, hthreshold); });
	}
	else if (command == "--highpassdir") {
		timed_run("--highpassdir", [&]{ op_highpass_dir(img, need("mask")); });
	}
	else if (command == "--phase") {
		double l = std::stod(need("l"));
		double k = std::stod(need("k"));
		timed_run("--phase", [&]{ op_phase_modification(img, l, k); });
	}


	else {
        cerr << "Unknown command: " << command << "\n";
        print_help();
        return 1;
    }

    if (!(command == "--cmean" || command == "--cvariance" || command == "--cstdev" ||
          command == "--cvarcoi" || command == "--casyco" || command == "--casycoo" ||
          command == "--cvarcoii" || command == "--centropy" ||
          command == "--mse" || command == "--pmse" || command == "--snr" || command == "--psnr" || command == "--md")) {
        if (!save_image(need("out"), img)) return 3;
        cout << "Saved: " << kv["out"] << endl;
    }
    return 0;
}

// cl /std:c++17 /EHsc /O2 /D cimg_display=0 /D NOMINMAX main.cpp /link shell32.lib
