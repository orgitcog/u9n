// ESNCapabilityBenchmark.cpp
// Task-level capability benchmark for the Deep Tree Echo reservoir
// (DTEReservoirCore + DTERidgeReadout). Standard reservoir-computing tasks:
//   1. Linear memory capacity (Jaeger 2002)
//   2. NARMA-10 one-step prediction (NRMSE)
//   3. Mackey-Glass (tau=17) one-step prediction (NRMSE)
// Baseline for 2 and 3: ridge regression on a 20-tap delay line of raw inputs.
// Results are reported in DEEP_TREE_ECHO_AGI_EVALUATION.md.
//
// Standalone (no Unreal Engine). Takes about 5 minutes on 4 cores:
//   g++ -std=c++17 -O2 -DNDEBUG \
//     -I DeepTreeEcho/Reservoir -I DeepTreeEcho \
//     -I ReservoirEcho/external/taskflow-3.8.0/3rd-party/eigen-3.3.7 \
//     DeepTreeEcho/Testing/Benchmarks/ESNCapabilityBenchmark.cpp -o esn_bench && ./esn_bench
#include "Inference/DTEReservoirCore.cpp"
#include "Inference/DTERidgeReadout.cpp"

#include <cstdio>
#include <random>
#include <vector>
#include <cmath>
#include <algorithm>

using Eigen::MatrixXd;
using Eigen::VectorXd;

static double nrmse(const VectorXd& y, const VectorXd& t) {
    double var = (t.array() - t.mean()).square().mean();
    return std::sqrt((y - t).array().square().mean() / var);
}

// states: N x T (columns = time). Train on [wash, split), test on [split, T).
static VectorXd fit_predict(const MatrixXd& S, const VectorXd& target, int wash, int split, double lambda) {
    int N = (int)S.rows(), T = (int)S.cols();
    dte::DTERidgeReadout ro;
    ro.initialize(N, 1, lambda);
    MatrixXd Str = S.block(0, wash, N, split - wash);
    MatrixXd Ytr = target.segment(wash, split - wash).transpose();
    ro.train(Str, Ytr);
    VectorXd out(T - split);
    for (int t = split; t < T; ++t) out(t - split) = ro.predict(VectorXd(S.col(t)))(0);
    return out;
}

static MatrixXd run_esn(const VectorXd& u, int N, double rho, double alpha, double insc, unsigned seed) {
    dte::DTEReservoirCore r;
    r.initialize(1, N, rho, alpha, 0.9, insc, seed);
    MatrixXd U(1, u.size());
    U.row(0) = u.transpose();
    return r.run(U);
}

static MatrixXd delay_line(const VectorXd& u, int taps) {
    MatrixXd D = MatrixXd::Zero(taps, u.size());
    for (int t = 0; t < u.size(); ++t)
        for (int k = 0; k < taps; ++k)
            if (t - k >= 0) D(k, t) = u(t - k);
    return D;
}

static void mean_std(const std::vector<double>& v, double& m, double& s) {
    m = 0; for (double x : v) m += x; m /= v.size();
    s = 0; for (double x : v) s += (x - m) * (x - m); s = std::sqrt(s / v.size());
}

int main() {
    const int T = 5000, wash = 200, split = 4000;
    const unsigned seeds[] = {1, 2, 3, 4, 5};

    // ---------------- 1. Memory capacity ----------------
    for (int N : {100, 400}) {
        std::vector<double> mcs;
        for (unsigned seed : seeds) {
            std::mt19937 g(1000 + seed);
            std::uniform_real_distribution<double> d(-0.5, 0.5);
            VectorXd u(T); for (int t = 0; t < T; ++t) u(t) = d(g);
            // linear-ish regime for MC: small input scaling, rho near 1
            MatrixXd S = run_esn(u, N, 0.95, 1.0, 0.1, seed);
            double mc = 0;
            for (int k = 1; k <= 2 * N; ++k) {
                VectorXd tgt = VectorXd::Zero(T);
                for (int t = k; t < T; ++t) tgt(t) = u(t - k);
                VectorXd y = fit_predict(S, tgt, wash, split, 1e-8);
                VectorXd tt = tgt.segment(split, T - split);
                double c = ((y.array() - y.mean()) * (tt.array() - tt.mean())).sum();
                double r2 = c * c / ((y.array() - y.mean()).square().sum() * (tt.array() - tt.mean()).square().sum());
                mc += r2;
            }
            mcs.push_back(mc);
        }
        double m, s; mean_std(mcs, m, s);
        std::printf("MC  N=%-4d  memory capacity = %6.1f +/- %.1f   (theoretical max = %d)\n", N, m, s, N);
    }

    // ---------------- 2. NARMA-10 ----------------
    auto narma = [&](unsigned seed, VectorXd& u, VectorXd& y) {
        std::mt19937 g(2000 + seed);
        std::uniform_real_distribution<double> d(0.0, 0.5);
        u.resize(T); y = VectorXd::Zero(T);
        for (int t = 0; t < T; ++t) u(t) = d(g);
        for (int t = 9; t < T - 1; ++t) {
            double s = 0; for (int i = 0; i < 10; ++i) s += y(t - i);
            y(t + 1) = 0.3 * y(t) + 0.05 * y(t) * s + 1.5 * u(t - 9) * u(t) + 0.1;
        }
    };
    // small hyperparameter grid, selected on a held-out validation slice of the training data
    struct HP { double rho, alpha, insc; };
    std::vector<HP> grid;
    for (double rho : {0.8, 0.95, 1.1}) for (double a : {0.3, 0.6, 1.0}) for (double s : {0.1, 0.5, 1.0}) grid.push_back({rho, a, s});

    auto task = [&](const char* name, auto gen) {
        for (int N : {100, 400}) {
            std::vector<double> esn_e, base_e, def_e;
            for (unsigned seed : seeds) {
                VectorXd u, y; gen(seed, u, y);
                // target: predict y(t+1) from inputs up to t
                VectorXd tgt = VectorXd::Zero(T);
                for (int t = 0; t < T - 1; ++t) tgt(t) = y(t + 1);
                int Te = T - 1;
                VectorXd ttest = tgt.segment(split, Te - split);
                // hyperparameter selection on validation [3000,4000)
                double best = 1e9; HP bh{};
                for (auto h : grid) {
                    MatrixXd S = run_esn(u, N, h.rho, h.alpha, h.insc, seed);
                    VectorXd yv = fit_predict(S.leftCols(split), tgt.head(split), wash, 3000, 1e-6);
                    double e = nrmse(yv, tgt.segment(3000, split - 3000));
                    if (e < best) { best = e; bh = h; }
                }
                MatrixXd S = run_esn(u, N, bh.rho, bh.alpha, bh.insc, seed);
                esn_e.push_back(nrmse(fit_predict(S.leftCols(Te), tgt.head(Te), wash, split, 1e-6), ttest));
                MatrixXd Sd = run_esn(u, N, 0.9, 0.3, 1.0, seed);  // repo defaults
                def_e.push_back(nrmse(fit_predict(Sd.leftCols(Te), tgt.head(Te), wash, split, 1e-6), ttest));
                MatrixXd D = delay_line(u, 20);
                base_e.push_back(nrmse(fit_predict(D.leftCols(Te), tgt.head(Te), wash, split, 1e-6), ttest));
            }
            double m1, s1, m2, s2, m3, s3;
            mean_std(esn_e, m1, s1); mean_std(def_e, m2, s2); mean_std(base_e, m3, s3);
            std::printf("%-11s N=%-4d NRMSE  ESN(tuned) %.3f +/- %.3f | ESN(defaults) %.3f +/- %.3f | linear delay-line %.3f +/- %.3f\n",
                        name, N, m1, s1, m2, s2, m3, s3);
        }
    };

    task("NARMA-10", narma);

    // ---------------- 3. Mackey-Glass tau=17 ----------------
    auto mg = [&](unsigned seed, VectorXd& u, VectorXd& y) {
        const int tau = 17, sub = 10; const double dt = 0.1;
        int hist = tau * sub, steps = (T + 500) * sub;
        std::vector<double> x(steps + hist, 1.2 + 0.01 * seed);
        for (int i = hist; i < steps + hist - 1; ++i) {
            double xt = x[i - hist];
            x[i + 1] = x[i] + dt * (0.2 * xt / (1 + std::pow(xt, 10)) - 0.1 * x[i]);
        }
        u.resize(T);
        for (int t = 0; t < T; ++t) u(t) = std::tanh(x[hist + (t + 500) * sub] - 1.0);
        y = u;  // one-step-ahead prediction of the series itself
    };
    task("MackeyGlass", mg);
    return 0;
}
