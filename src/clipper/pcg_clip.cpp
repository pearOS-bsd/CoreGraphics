/* ClipperLib behind the C interface of pcg_clip.h, with the metadata of an intersection point computed the way
 * macOS 26.7.2 does it (clipper_interpolate_intersection_metadata, interpolate_values_for_point).  BSD-2-Clause. */
#include <cmath>
#include <cstdlib>
#include <cstring>
#include "clipper.hpp"
#include "pcg_clip.h"

using ClipperLib::IntPoint;

static float interpolate(const IntPoint &a, const IntPoint &b, const IntPoint &pt, float v0, float v1) {
    if (std::fabs(v0 - v1) > 1.0f) { /* the closing edge: position 0 stands for the position after the last element */
        if (v0 == 0) v0 = (float)((long long)v1 + 1);
        else if (v1 == 0) v1 = (float)((long long)v0 + 1);
    }
    long long ex = b.X - a.X, ey = b.Y - a.Y;
    double u = (double)((pt.X - a.X) * ex + (pt.Y - a.Y) * ey) / (double)(ex * ex + ey * ey);
    return (float)((double)v1 * u + (1.0 - u) * (double)v0);
}
static void edge_meta(const IntPoint &bot, const IntPoint &top, IntPoint &pt, int &slot) {
    for (int i = 0; i < 2; i++) {
        long long id = bot.Z.id[i];
        if (id == -1) continue;
        double t0 = bot.Z.t[i];
        for (int j = 0; j < 2; j++) {
            double t1 = top.Z.id[j] == id ? top.Z.t[j] : 0;
            if (top.Z.id[j] != id || !(std::fabs(t0 - t1) <= 1.0 || t1 == 0 || t0 == 0)) continue;
            if (slot >= 2) return;
            pt.Z.id[slot] = id;
            pt.Z.t[slot] = interpolate(bot, top, pt, (float)t0, (float)t1);
            slot++;
            break;
        }
    }
}
static void zfill(IntPoint &e1bot, IntPoint &e1top, IntPoint &e2bot, IntPoint &e2top, IntPoint &pt) {
    int slot = 0;
    edge_meta(e1bot, e1top, pt, slot);
    edge_meta(e2bot, e2top, pt, slot);
}

static void *grow(void *p, size_t n, size_t &cap, size_t size) {
    if (n < cap) return p;
    cap = cap ? cap * 2 : 16;
    return std::realloc(p, cap * size);
}
extern "C" void pcg_ipath_add(pcg_ipath *path, pcg_ipt pt) {
    path->pt = (pcg_ipt *)grow(path->pt, path->n, path->cap, sizeof(pcg_ipt));
    path->pt[path->n++] = pt;
}
extern "C" void pcg_ipaths_add(pcg_ipaths *paths, pcg_ipath path) {
    paths->p = (pcg_ipath *)grow(paths->p, paths->n, paths->cap, sizeof(pcg_ipath));
    paths->p[paths->n++] = path;
}
extern "C" void pcg_ipaths_free(pcg_ipaths *paths) {
    for (size_t i = 0; i < paths->n; i++) std::free(paths->p[i].pt);
    std::free(paths->p);
    paths->p = 0; paths->n = paths->cap = 0;
}
static void add(ClipperLib::Clipper &c, const pcg_ipaths *in, ClipperLib::PolyType type, bool closed = true) {
    for (size_t i = 0; i < in->n; i++) {
        ClipperLib::Path path;
        path.reserve(in->p[i].n);
        for (size_t k = 0; k < in->p[i].n; k++) {
            const pcg_ipt &s = in->p[i].pt[k];
            IntPoint q(s.x, s.y);
            std::memcpy(q.Z.id, s.id, sizeof s.id);
            std::memcpy(q.Z.t, s.t, sizeof s.t);
            path.push_back(q);
        }
        c.AddPath(path, type, closed);
    }
}
static void take(const ClipperLib::Path &in, pcg_ipaths *out) {
    pcg_ipath path = {0, 0, 0};
    for (size_t k = 0; k < in.size(); k++) {
        const IntPoint &s = in[k];
        pcg_ipt q = {s.X, s.Y, {s.Z.id[0], s.Z.id[1]}, {s.Z.t[0], s.Z.t[1]}};
        pcg_ipath_add(&path, q);
    }
    pcg_ipaths_add(out, path);
}
static void setup(ClipperLib::Clipper &c) {
    c.ZFillFunction(zfill);
    c.PreserveCollinear(true); /* set together with the metadata callback */
}
static ClipperLib::PolyFillType fill(int evenodd) { return evenodd ? ClipperLib::pftEvenOdd : ClipperLib::pftNonZero; }
extern "C" int pcg_clip(int op, const pcg_ipaths *subject, const pcg_ipaths *clip, int subject_evenodd, int clip_evenodd,
                        pcg_ipaths *out) {
    try {
        ClipperLib::Clipper c;
        setup(c);
        add(c, subject, ClipperLib::ptSubject);
        add(c, clip, ClipperLib::ptClip);
        ClipperLib::Paths solution;
        c.Execute((ClipperLib::ClipType)op, solution, fill(subject_evenodd), fill(clip_evenodd));
        for (size_t i = 0; i < solution.size(); i++) take(solution[i], out);
        return 0;
    } catch (...) {
        return -1;
    }
}
extern "C" int pcg_clip_open(int op, const pcg_ipaths *subject, const pcg_ipaths *clip, int evenodd, pcg_ipaths *out) {
    try {
        ClipperLib::Clipper c;
        setup(c);
        add(c, subject, ClipperLib::ptSubject, false);
        add(c, clip, ClipperLib::ptClip);
        ClipperLib::PolyTree tree;
        c.Execute((ClipperLib::ClipType)op, tree, fill(evenodd), fill(evenodd));
        for (ClipperLib::PolyNode *n = tree.GetFirst(); n; n = n->GetNext())
            if (n->IsOpen()) take(n->Contour, out);
        return 0;
    } catch (...) {
        return -1;
    }
}
static void walk(const ClipperLib::PolyNode &node, int at, pcg_ipaths *out, int **parent) {
    for (size_t i = 0; i < node.Childs.size(); i++) {
        int me = (int)out->n;
        take(node.Childs[i]->Contour, out);
        *parent = (int *)std::realloc(*parent, out->n * sizeof(int));
        (*parent)[me] = at;
        walk(*node.Childs[i], me, out, parent);
    }
}
extern "C" int pcg_clip_tree(const pcg_ipaths *subject, int evenodd, pcg_ipaths *out, int **parent) {
    try {
        ClipperLib::Clipper c;
        setup(c);
        add(c, subject, ClipperLib::ptSubject);
        ClipperLib::PolyTree tree;
        c.Execute(ClipperLib::ctUnion, tree, fill(evenodd), fill(evenodd));
        walk(tree, -1, out, parent);
        return 0;
    } catch (...) {
        return -1;
    }
}
