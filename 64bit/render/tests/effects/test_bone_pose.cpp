// render/tests/effects/test_bone_pose.cpp - ticket 0838: BonePoser (c5r/effects/bone_pose.h) poses a prop bone as the unit
// module draws the figure. Install-backed: the install (C5R_GAME_DIR; VP as DLC there, else its mod roots, units_mods.h)
// and its string databases; the mobile SAM's art read at run time, its programs made by the product's controller
// (Controller over ResolverArtSource and ClipGraphFactory, as srv_units_anim's AnimRunner and bench_frame make them);
// nothing of the game's files in git (D83). A small hand-written database names the SAM's art rows (as in a VP database:
// ART_DEF_UNIT_MOBILE_SAM, member ART_DEF_UNIT_MEMBER_MOBILESAM x 3, Scale 0.11, Assets/Units/MobileSAM/MobileSAM.fxsxml).
//
//   (1) idle, fortify and walk: every figure's program at several times; the three rocket bones tank_bone_missile01..03
//       from BonePoser equal the module's drawn bone (poseFigureProgram's palette rows of the mesh that binds the bone,
//       masks resolved as ControllerPose::rows resolves them, the bone's world recovered from its row and its inverse
//       rest world) within 1e-4 world units and 1e-4 per quaternion component; a program with a masked blend is counted
//       `masked`, one without one is posed as before (the dominant Sample's pose, bit for bit);
//   (2) the defect of 0817 reproduced: in the fortify clip the pre-0838 rule (the dominant Sample: the aim clip) puts
//       the rockets more than 1 world unit away from the drawn launcher;
//   (3) a program with an unmasked blend of two of the SAM's real clips poses as before, bit for bit: at w 0.3 as its
//       a side alone, at w 0.7 as its b side alone (the dominant rule, lead-0673 #19352);
//   (4) refusals: a masked program whose mask index is out of range, and one whose blend names a later node, are
//       refused with a reason and count no `ok`.
// C5R_BONE_POSE_BENCH=N (optional): N interleaved rounds (at least 6) of the per-ask time, the pre-0838 rule against
// 0838's, on the fortify programs; prints the statistics of docs/briefs/PERFORMANCE.md (an indication on the machine
// that runs it, COMMON 23). A missing input skips (exit 77), which build.py counts as a failure.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "c5models/anim.h"
#include "c5models/art.h"
#include "c5models/gr2.h"
#include "c5r/effects/bone_pose.h"
#include "c5r/effects/projectile.h"
#include "c5r/gamefs/gamefiles.h"
#include "c5r/unitanim/controller.h"
#include "c5r/unitanim/controller_pose.h"
#include "c5r/unitanim/driver.h"
#include "c5r/units/art.h"
#include "c5r/units/draw.h"
#include "c5r/units/pose.h"
#include "../units/units_mods.h"
#include "../units/units_testkit.h"

using namespace c5r;
using namespace c5r::unitanim;
using units_test::tsv;

namespace {

const char* kArt = "ART_DEF_UNIT_MOBILE_SAM";
const char* kRockets[3] = {"tank_bone_missile01", "tank_bone_missile02", "tank_bone_missile03"};
const double kDt = 1.0 / 30.0;

void addTables(c5m::TsvTables& db) {
    c5m::Error e;
    CHECK(db.add("Units", tsv({{"Type", "UnitArtInfo", "UnitArtInfoCulturalVariation", "UnitArtInfoEraVariation"},
                               {"UNIT_MOBILE_SAM", kArt, "0", "0"}}),
                 &e));
    CHECK(db.add("ArtDefine_UnitInfos", tsv({{"Type", "Formation", "DamageStates"}, {kArt, "Vehicle", "1"}}), &e));
    CHECK(db.add("ArtDefine_UnitInfoMemberInfos", tsv({{"UnitInfoType", "UnitMemberInfoType", "NumMembers"},
                                                       {kArt, "ART_DEF_UNIT_MEMBER_MOBILESAM", "3"}}),
                 &e));
    CHECK(db.add("ArtDefine_UnitMemberInfos",
                 tsv({{"Type", "Scale", "ZOffset", "Domain", "Model", "MaterialTypeTag"},
                      {"ART_DEF_UNIT_MEMBER_MOBILESAM", "0.10999999940395355", "\\N", "",
                       "Assets/Units/MobileSAM/MobileSAM.fxsxml", "METAL"}}),
                 &e));
    CHECK(db.add("Eras", tsv({{"Type", "ArtPrefix"}, {"ERA_MODERN", "MODERN"}}), &e));
    CHECK(db.add("Civilizations", tsv({{"Type", "ArtStyleType", "ArtStyleSuffix"},
                                       {"CIVILIZATION_EGYPT", "ARTSTYLE_MIDDLE_EAST", "_AFRI"}}),
                 &e));
    CHECK(db.add("MinorCivilizations", tsv({{"Type", "ArtStyleType", "ArtStyleSuffix"}}), &e));
    CHECK(db.add("PlayerColors", tsv({{"Type", "SecondaryColor"}, {"PLAYERCOLOR_EGYPT", "COLOR_P"}}), &e));
    CHECK(db.add("Colors", tsv({{"Type", "Red", "Green", "Blue", "Alpha"}, {"COLOR_P", "0.5", "0.5", "0.0", "1.0"}}),
                 &e));
}

units::PlayerInput player() {
    units::PlayerInput p;
    p.player = 0;
    p.colour = "PLAYERCOLOR_EGYPT";
    p.art_style = "ARTSTYLE_MIDDLE_EAST";
    p.era = "ERA_MODERN";
    return p;
}

// The install, the SAM's art, its model file and the module's pose model of it.
struct Sam {
    gamefs::GameFiles gf;
    std::unique_ptr<units::GameFilesProvider> files;
    c5m::StringDatabase strings;
    c5m::TsvTables db;
    units::ArtResolver resolver;
    units::UnitArt art;
    c5m::FileInfo info;
    units::PoseModel pm;
    std::unique_ptr<units::ClipCache> cache;
    Sam() {
        const std::string dir = test::gameDir();
        gamefs::GameFiles::Options o;
        o.extraLooseRoots = units_test::installModRoots(dir);
        CHECK_OK(gf.open(gamefs::fromUtf8(dir), o));
        files.reset(new units::GameFilesProvider(gf));
        CHECK_UNIT(units::loadStringDatabases(gf.names(), *files, strings), units::UnitCode::Ok);
        addTables(db);
        CHECK_UNIT(resolver.open(db, *files), units::UnitCode::Ok);
        const units::UnitStatus rs = resolver.resolve(kArt, art);
        if (!rs.ok() || art.members.empty()) test::skip(std::string(kArt) + " does not resolve: " + rs.text);
        const units::MemberArt& m = art.members[0];
        const std::string gr2 = c5m::basename_lower(m.files.mesh.name);
        c5m::Bytes b;
        if (gr2.empty() || !files->read(gr2, b, nullptr)) test::skip("the SAM's .gr2 (" + gr2 + ") is not in the install");
        c5m::Error e;
        CHECK(c5m::read_gr2(b.data(), b.size(), &strings, info, &e));
        std::vector<c5m::FxsAnimation> anims;
        for (const c5m::ResolvedAnimation& ra : m.files.animations) {
            c5m::FxsAnimation fa;
            fa.file = ra.file.name;
            fa.ec_text = ra.ec_text;
            fa.ec = ra.ec;
            fa.name = ra.name;
            anims.push_back(std::move(fa));
        }
        CHECK(units::buildPoseModel(info, anims, gr2, pm).ok());
        cache.reset(new units::ClipCache(units::clipLoaderFromProvider(*files, &strings)));
        std::printf("SAM: member %s x %d, scale %g, %s: %zu skeleton(s), %zu mesh(es), %zu animations\n",
                    m.member.c_str(), m.count, m.scale, gr2.c_str(), info.skeletons.size(), info.meshes.size(),
                    m.files.animations.size());
    }
    const units::MemberArt& member(uint32_t i) const { return art.members[i < art.members.size() ? i : 0]; }
};

// The product's controller over the SAM: one unit (player 0, id 1) in the start scene.
struct Run {
    units::ModulePose module;
    ResolverArtSource artsrc;
    ClipGraphFactory graphs;
    ControllerOptions co;
    Controller c;
    uint64_t seq = 0;
    double t = 0;
    explicit Run(Sam& s)
        : module(*s.files, &s.strings), artsrc(s.resolver), graphs(units::clipLoaderFromProvider(*s.files, &s.strings)) {
        graphs.options.hold_from_continue = true;
        co.strings = &s.strings;
        c.open(*s.files, artsrc, graphs, co);
        c.addPlayers({player()});
        units::UnitScene sc;
        sc.players.push_back(player());
        units::UnitInput u;
        u.player = 0;
        u.id = 1;
        u.unit_type = "UNIT_MOBILE_SAM";
        u.art_row = kArt;
        u.facing = 2;
        sc.units.push_back(u);
        c.start(sc);
    }
    void step(std::vector<TimelineEvent> events = {}) {
        TimelineFrame f;
        f.seq = ++seq;
        f.dt = kDt;
        f.events = std::move(events);
        const AnimStatus st = c.apply(f);
        if (!st.ok()) std::printf("  apply at %.3f s: %s: %s\n", t, name(st.code), st.text.c_str());
        CHECK(st.ok());
        t += kDt;
    }
    void until(double s) {
        while (t + 1e-9 < s) step();
    }
};

TimelineEvent ev(EventKind k, int32_t a = 0, int32_t b = 0) {
    TimelineEvent e;
    e.kind = k;
    e.player = 0;
    e.id = 1;
    e.a = a;
    e.b = b;
    return e;
}

bool masked(const PoseProgram& p) {
    for (const PoseNode& n : p.nodes)
        if (n.kind == PoseNode::Blend && n.mask >= 0) return true;
    return false;
}

// The pre-0838 rule (bone_pose.cpp dominant()): from the last node, at each blend the side of the larger weight.
PoseProgram dominantOnly(const PoseProgram& p) {
    PoseProgram out;
    int32_t i = static_cast<int32_t>(p.nodes.size()) - 1;
    while (i >= 0 && p.nodes[static_cast<size_t>(i)].kind == PoseNode::Blend) {
        const PoseNode& n = p.nodes[static_cast<size_t>(i)];
        i = n.w < 0.5f ? n.a : n.b;
    }
    if (i >= 0) out.nodes.push_back(p.nodes[static_cast<size_t>(i)]);
    return out;
}

std::string describe(const PoseProgram& p) {
    std::string s;
    char buf[160];
    for (size_t k = 0; k < p.nodes.size(); ++k) {
        const PoseNode& n = p.nodes[k];
        if (n.kind == PoseNode::Sample)
            std::snprintf(buf, sizeof buf, "%s[%zu] sample ec %d %s t %.3f", k ? "; " : "", k, n.ec, n.clip.c_str(), n.t);
        else
            std::snprintf(buf, sizeof buf, "%s[%zu] blend %d,%d w %.3f mask %d", k ? "; " : "", k, n.a, n.b, n.w, n.mask);
        s += buf;
    }
    for (const TrackMaskWeights& m : p.masks) s += " | mask " + m.binding;
    return s;
}

// The module's drawn bone: the palette rows of a mesh that binds it (yaw 0, scale 1, T 0: the rows are the skin rows
// W x IW), times the bone's rest world (IW^-1, in double). False when no mesh binds the bone.
bool drawnBone(Sam& s, const PoseProgram& prog, const std::string& bone, double W[12], std::string* why = nullptr) {
    for (uint32_t mi = 0; mi < s.pm.meshes.size(); ++mi) {
        const units::PoseModel::MeshBind& mb = s.pm.meshes[mi];
        if (mb.skeleton < 0) continue;
        const c5m::Skeleton& sk = s.pm.skeletons[static_cast<size_t>(mb.skeleton)];
        size_t k = 0;
        for (; k < mb.bones.size(); ++k)
            if (sk.bones[static_cast<size_t>(mb.bones[k])].name == bone) break;
        if (k == mb.bones.size()) continue;
        PoseProgram resolved = prog;   // ControllerPose::rows: the masks for the mesh's skeleton
        const AnimStatus ms = resolveTrackMasks(s.info, meshSkeleton(s.info, mi), resolved);
        if (!ms.ok()) {
            if (why) *why = ms.text;
            return false;
        }
        const float T[3] = {0, 0, 0};
        std::vector<units::MeshPalette> out;
        const units::PoseStatus st = units::poseFigureProgram(*s.cache, s.pm, resolved, 1.0f, 0.0f, T, {mi}, out);
        if (!st.ok() || out.size() != 1 || out[0].rows.size() <= k) {
            if (why) *why = st.str();
            return false;
        }
        const c5m::Row34& r = out[0].rows[k];
        const c5m::Mat4& iw = s.pm.inverse_world[static_cast<size_t>(mb.skeleton)][static_cast<size_t>(mb.bones[k])];
        // IW^-1 for an affine IW: [A | b]^-1 = [A^-1 | -A^-1 b]
        double A[9], Ai[9];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) A[i * 3 + j] = iw[i * 4 + j];
        const double det = A[0] * (A[4] * A[8] - A[5] * A[7]) - A[1] * (A[3] * A[8] - A[5] * A[6]) +
                           A[2] * (A[3] * A[7] - A[4] * A[6]);
        if (!(std::fabs(det) > 1e-12)) return false;
        Ai[0] = (A[4] * A[8] - A[5] * A[7]) / det;
        Ai[1] = (A[2] * A[7] - A[1] * A[8]) / det;
        Ai[2] = (A[1] * A[5] - A[2] * A[4]) / det;
        Ai[3] = (A[5] * A[6] - A[3] * A[8]) / det;
        Ai[4] = (A[0] * A[8] - A[2] * A[6]) / det;
        Ai[5] = (A[2] * A[3] - A[0] * A[5]) / det;
        Ai[6] = (A[3] * A[7] - A[4] * A[6]) / det;
        Ai[7] = (A[1] * A[6] - A[0] * A[7]) / det;
        Ai[8] = (A[0] * A[4] - A[1] * A[3]) / det;
        double R[16] = {0};
        for (int i = 0; i < 3; ++i) {
            for (int j = 0; j < 3; ++j) R[i * 4 + j] = Ai[i * 3 + j];
            R[i * 4 + 3] = -(Ai[i * 3 + 0] * iw[3] + Ai[i * 3 + 1] * iw[7] + Ai[i * 3 + 2] * iw[11]);
        }
        R[15] = 1;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 4; ++j) {
                double v = 0;
                for (int q = 0; q < 4; ++q) v += static_cast<double>(r[static_cast<size_t>(i * 4 + q)]) * R[q * 4 + j];
                W[i * 4 + j] = v;
            }
        return true;
    }
    if (why) *why = "no mesh binds " + bone;
    return false;
}

bool boundByMesh(const Sam& s, int32_t skel, int32_t bone) {
    for (const units::PoseModel::MeshBind& mb : s.pm.meshes)
        if (mb.skeleton == skel)
            for (int32_t b : mb.bones)
                if (b == bone) return true;
    return false;
}

// Bone b's local transform in the module's stock basis from the program's last node, for a bone whose blend weight
// (w x its mask weight, masks resolved for the skeleton) is exactly 0 or 1, so that the per-bone blend is one side
// (blendfit's lerp at 0 or 1). False (why) for any other weight or a side that is not a Sample.
bool sideLocal(Sam& s, const PoseProgram& resolved, int32_t skel, int32_t b, double L[16], std::string& why) {
    const c5m::Skeleton& sk = s.pm.skeletons[static_cast<size_t>(skel)];
    const PoseNode* node = &resolved.nodes.back();
    if (node->kind == PoseNode::Blend) {
        float m = 1;
        if (node->mask >= 0) {
            const TrackMaskWeights& tm = resolved.masks[static_cast<size_t>(node->mask)];
            m = tm.default_weight;
            for (size_t j = 0; j < tm.bones.size(); ++j)
                if (tm.bones[j] == sk.bones[static_cast<size_t>(b)].name) {
                    m = tm.weights[j];
                    break;
                }
        }
        const float e = node->w * m;
        if (e != 0.0f && e != 1.0f) {
            why = "bone " + sk.bones[static_cast<size_t>(b)].name + ": blend weight " + std::to_string(e);
            return false;
        }
        node = &resolved.nodes[static_cast<size_t>(e == 0.0f ? node->a : node->b)];
    }
    if (node->kind != PoseNode::Sample) {
        why = "a nested blend";
        return false;
    }
    const units::CachedClip* cc = nullptr;
    const units::PoseStatus st = s.cache->get(s.pm, node->clip, static_cast<uint32_t>(skel), cc);
    if (!st.ok() || !cc) {
        why = st.str();
        return false;
    }
    const int32_t ti = static_cast<size_t>(b) < cc->bound.bone_track.size() ? cc->bound.bone_track[static_cast<size_t>(b)] : -1;
    c5m::Mat4 l;
    if (ti < 0) {
        l = s.pm.rest[static_cast<size_t>(skel)][static_cast<size_t>(b)];   // already in the stock basis
    } else {
        const c5m::ClipTrack& tr = cc->bound.tracks[static_cast<size_t>(ti)];
        const float tc = c5m::clip_time(node->t, cc->duration, false);
        float p[3], q[4], ss[9];
        c5m::eval_curve(tr.position, tc, false, p);
        c5m::eval_curve(tr.orientation, tc, true, q);
        c5m::eval_curve(tr.scale_shear, tc, false, ss);
        l = c5m::compose_transform(p, q, ss);
        if (!cc->basis.identity) {   // M l M^-1, in double
            double M[9], Mi[9];
            for (int i = 0; i < 9; ++i) M[i] = cc->basis.m[i];
            const double det = M[0] * (M[4] * M[8] - M[5] * M[7]) - M[1] * (M[3] * M[8] - M[5] * M[6]) +
                               M[2] * (M[3] * M[7] - M[4] * M[6]);
            Mi[0] = (M[4] * M[8] - M[5] * M[7]) / det;
            Mi[1] = (M[2] * M[7] - M[1] * M[8]) / det;
            Mi[2] = (M[1] * M[5] - M[2] * M[4]) / det;
            Mi[3] = (M[5] * M[6] - M[3] * M[8]) / det;
            Mi[4] = (M[0] * M[8] - M[2] * M[6]) / det;
            Mi[5] = (M[2] * M[3] - M[0] * M[5]) / det;
            Mi[6] = (M[3] * M[7] - M[4] * M[6]) / det;
            Mi[7] = (M[1] * M[6] - M[0] * M[7]) / det;
            Mi[8] = (M[0] * M[4] - M[1] * M[3]) / det;
            double A[16] = {0}, Ai[16] = {0}, T1[16];
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) {
                    A[i * 4 + j] = M[i * 3 + j];
                    Ai[i * 4 + j] = Mi[i * 3 + j];
                }
            A[15] = Ai[15] = 1;
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j) {
                    double v = 0;
                    for (int k = 0; k < 4; ++k) v += A[i * 4 + k] * l[static_cast<size_t>(k * 4 + j)];
                    T1[i * 4 + j] = v;
                }
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j) {
                    double v = 0;
                    for (int k = 0; k < 4; ++k) v += T1[i * 4 + k] * Ai[k * 4 + j];
                    L[i * 4 + j] = v;
                }
            return true;
        }
    }
    for (int i = 0; i < 16; ++i) L[i] = l[static_cast<size_t>(i)];
    return true;
}

// The module's bone `bone`: drawn (a mesh binds it), else its nearest drawn ancestor's world times the locals down the
// chain, each the side its blend weight selects (the rockets: weight 0 under the aim layer, so the clip of node a).
bool moduleBone(Sam& s, const PoseProgram& prog, const std::string& bone, double W[12], std::string* why = nullptr) {
    if (s.pm.skeletons.empty()) return false;
    const int32_t skel = 0;   // the SAM has one skeleton (checked in the test)
    const c5m::Skeleton& sk = s.pm.skeletons[0];
    int32_t b = sk.find(bone);
    if (b < 0) {
        if (why) *why = "no bone " + bone;
        return false;
    }
    if (boundByMesh(s, skel, b)) return drawnBone(s, prog, bone, W, why);
    PoseProgram resolved = prog;
    if (!resolveTrackMasks(s.info, skel, resolved).ok()) return false;
    std::vector<int32_t> chain;   // b, its parent, ... up to (not including) the first drawn ancestor
    while (b >= 0 && !boundByMesh(s, skel, b)) {
        chain.push_back(b);
        b = sk.bones[static_cast<size_t>(b)].parent;
    }
    if (b < 0) {
        if (why) *why = bone + ": no drawn ancestor";
        return false;
    }
    std::string w;
    if (!drawnBone(s, prog, sk.bones[static_cast<size_t>(b)].name, W, &w)) {
        if (why) *why = w;
        return false;
    }
    for (size_t k = chain.size(); k-- > 0;) {
        double L[16];
        if (!sideLocal(s, resolved, skel, chain[k], L, w)) {
            if (why) *why = w;
            return false;
        }
        double R[12];
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 4; ++j) {
                double v = 0;
                for (int q = 0; q < 3; ++q) v += W[i * 4 + q] * L[q * 4 + j];
                if (j == 3) v += W[i * 4 + 3];
                R[i * 4 + j] = v;
            }
        std::memcpy(W, R, sizeof R);
    }
    return true;
}

// The module's bone at a figure frame, by BonePoser's placement rule (s Rz p + T; Rz R with R's columns normalised).
void placeModule(const double W[12], const effects::FigureFrame& f, float pos[3], float q[4]) {
    const double c = std::cos(f.yaw), sn = std::sin(f.yaw);
    const double Rz[9] = {c, -sn, 0, sn, c, 0, 0, 0, 1};
    const double T[3] = {f.x, f.y, f.z};
    for (int r = 0; r < 3; ++r) {
        double v = 0;
        for (int j = 0; j < 3; ++j) v += Rz[r * 3 + j] * W[j * 4 + 3];
        pos[r] = static_cast<float>(f.scale * v + T[r]);
    }
    double R[9];
    for (int col = 0; col < 3; ++col) {
        double l = 0;
        for (int r = 0; r < 3; ++r) l += W[r * 4 + col] * W[r * 4 + col];
        l = std::sqrt(l);
        for (int r = 0; r < 3; ++r) R[r * 3 + col] = W[r * 4 + col] / l;
    }
    effects::M4 M;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            double v = 0;
            for (int k = 0; k < 3; ++k) v += Rz[j * 3 + k] * R[k * 3 + i];   // G[j][i] = (Rz R)[j][i]
            M.m[i * 4 + j] = static_cast<float>(v);
        }
    effects::rotationQuaternion(M, q);
}

float dist3(const float a[3], const float b[3]) {
    return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}
float quatDiff(const float a[4], const float b[4]) {   // max component difference, sign of b chosen
    float d1 = 0, d2 = 0;
    for (int i = 0; i < 4; ++i) {
        d1 = std::max(d1, std::fabs(a[i] - b[i]));
        d2 = std::max(d2, std::fabs(a[i] + b[i]));
    }
    return std::min(d1, d2);
}

effects::FigureFrame frameOf(const Sam& s, uint32_t fig) {
    effects::FigureFrame f;
    f.x = 100.0f + 7.0f * static_cast<float>(fig);
    f.y = -40.0f;
    f.z = 3.5f;
    f.yaw = 0.7f + 0.3f * static_cast<float>(fig);
    f.scale = s.member(0).scale;
    return f;
}

struct Tally {
    size_t asks = 0, maskedAsks = 0, plainAsks = 0;
    float maxPos = 0, maxQuat = 0;
    float maxOld = 0;   // the pre-0838 rule's distance from the drawn bone
    size_t boundAsks = 0;
    float maxBoundPos = 0, maxBoundQuat = 0;
};

// Every figure program of the run's frame: the three rockets from BonePoser against the module's drawn bones, and the
// pre-0838 rule's answer for the record.
void checkFrame(Sam& s, Run& run, effects::BonePoser& poser, Tally& tl, const char* what) {
    const std::vector<FigureProgram>& progs = run.c.programs();
    CHECK(!progs.empty());
    for (const FigureProgram& fp : progs) {
        const units::MemberArt& m = s.member(fp.member);
        const bool mk = masked(fp.program);
        const effects::FigureFrame f = frameOf(s, fp.figure);
        for (const char* bone : kRockets) {
            float pos[3], q[4], mp[3], mq[4], op[3], oq[4];
            std::string why;
            const size_t ok0 = poser.counts().ok, m0 = poser.counts().masked;
            const bool ok = poser.boneWorld(m, fp.program, bone, f, pos, q, &why);
            if (!ok) std::printf("  %s figure %u %s: refused: %s\n", what, fp.figure, bone, why.c_str());
            CHECK(ok);
            if (!ok) continue;
            CHECK_EQ(poser.counts().ok, ok0 + 1);
            CHECK_EQ(poser.counts().masked, m0 + (mk ? 1u : 0u));
            double W[12];
            std::string mw;
            const bool have = moduleBone(s, fp.program, bone, W, &mw);
            if (!have) std::printf("  %s figure %u %s: no module bone: %s\n", what, fp.figure, bone, mw.c_str());
            CHECK(have);
            if (!have) continue;
            placeModule(W, f, mp, mq);
            const float dp = dist3(pos, mp), dq = quatDiff(q, mq);
            tl.maxPos = std::max(tl.maxPos, dp);
            tl.maxQuat = std::max(tl.maxQuat, dq);
            CHECK(dp <= 1e-4f);
            CHECK(dq <= 1e-4f);
            // the pre-0838 rule: the dominant Sample alone (exactly what main's boneWorld posed for this program)
            const PoseProgram dom = dominantOnly(fp.program);
            CHECK(poser.boneWorld(m, dom, bone, f, op, oq, &why));
            const float dold = dist3(op, mp);
            tl.maxOld = std::max(tl.maxOld, dold);
            if (!mk) {   // no masked blend: posed as before (the dominant Sample), bit for bit
                CHECK(std::memcmp(pos, op, sizeof pos) == 0);
                CHECK(std::memcmp(q, oq, sizeof q) == 0);
            }
            ++tl.asks;
            ++(mk ? tl.maskedAsks : tl.plainAsks);
        }
        // the mirror pinned to the module: every bone the mesh draws, BonePoser against the drawn rows
        for (const units::PoseModel::MeshBind& mb : s.pm.meshes) {
            if (mb.skeleton < 0) continue;
            for (int32_t bi : mb.bones) {
                const std::string& bn = s.pm.skeletons[static_cast<size_t>(mb.skeleton)].bones[static_cast<size_t>(bi)].name;
                float pos[3], q[4], mp[3], mq[4];
                std::string why;
                double W[12];
                CHECK(poser.boneWorld(m, fp.program, bn, f, pos, q, &why));
                CHECK(drawnBone(s, fp.program, bn, W, &why));
                placeModule(W, f, mp, mq);
                const float dp = dist3(pos, mp), dq = quatDiff(q, mq);
                tl.maxBoundPos = std::max(tl.maxBoundPos, dp);
                tl.maxBoundQuat = std::max(tl.maxBoundQuat, dq);
                CHECK(dp <= 1e-4f);
                CHECK(dq <= 1e-4f);
                ++tl.boundAsks;
            }
        }
    }
}

void report(const char* what, const Tally& tl) {
    std::printf("%s: %zu asks (%zu masked programs, %zu plain); 0838's rule against the drawn bone: max %.2e world units, "
                "max %.2e per quaternion component; the pre-0838 rule's distance from the drawn bone: max %.3f world "
                "units\n",
                what, tl.asks, tl.maskedAsks, tl.plainAsks, tl.maxPos, tl.maxQuat, tl.maxOld);
    std::printf("%s: the mirror against the module's drawn rows on every drawn bone: %zu asks, max %.2e world units, max "
                "%.2e per quaternion component\n",
                what, tl.boundAsks, tl.maxBoundPos, tl.maxBoundQuat);
}

C5R_TEST(sam_rockets_follow_the_drawn_launcher) {
    Sam s;
    Run run(s);
    effects::BonePoser poser(*s.files, &s.strings);
    // the skeleton's rockets and the mask data (for the record)
    for (const c5m::Skeleton& sk : s.info.skeletons)
        for (const c5m::Bone& b : sk.bones) {
            float w = -1;
            const bool has = b.track_mask("TrackMaskAIM_LAYER", w);
            if (b.name.find("missile") != std::string::npos || b.name.find("AIM") != std::string::npos ||
                b.name.find("aim") != std::string::npos)
                std::printf("  skeleton %s bone %s parent %d: AIM_LAYER %s %g\n", sk.name.c_str(), b.name.c_str(),
                            b.parent, has ? "weight" : "none", has ? w : 0.0f);
        }
    CHECK_EQ(s.pm.skeletons.size(), static_cast<size_t>(1));
    for (const units::PoseModel::MeshBind& mb : s.pm.meshes)
        std::printf("  mesh %s: skeleton %d, %zu bound bones\n", mb.name.c_str(), mb.skeleton, mb.bones.size());
    for (const char* bone : kRockets) {
        const c5m::Skeleton& sk = s.pm.skeletons[0];
        std::string chain;
        for (int32_t b = sk.find(bone); b >= 0; b = sk.bones[static_cast<size_t>(b)].parent) {
            chain += (chain.empty() ? "" : " <- ") + sk.bones[static_cast<size_t>(b)].name;
            if (boundByMesh(s, 0, b)) {
                chain += " (drawn)";
                break;
            }
        }
        std::printf("  %s\n", chain.c_str());
    }

    // idle: after the start
    Tally idle;
    for (double at : {0.5, 1.5, 3.0}) {
        run.until(at);
        if (at == 0.5) std::printf("idle program (figure 0): %s\n", describe(run.c.programs().at(0).program).c_str());
        checkFrame(s, run, poser, idle, "idle");
    }
    report("idle", idle);

    // fortify: the launcher rises (1500, then 1520's loop)
    Tally fort;
    run.step({ev(EventKind::Fortify, 1)});
    const double f0 = run.t;
    bool printed = false;
    for (double dt : {0.2, 0.5, 1.0, 1.5, 2.0, 3.0, 4.5}) {
        run.until(f0 + dt);
        if (!printed || dt == 3.0) {
            std::printf("fortify program at +%.1f s (figure 0): %s\n", dt, describe(run.c.programs().at(0).program).c_str());
            printed = true;
        }
        checkFrame(s, run, poser, fort, "fortify");
    }
    report("fortify", fort);
    CHECK(fort.maskedAsks > 0);
    CHECK(fort.maxOld > 1.0f);   // 0817's defect: the pre-0838 rule leaves the rockets off the raised launcher

    // walk: unfortify, then a move of 3 plots
    Tally walk;
    run.step({ev(EventKind::Fortify, 0)});
    run.until(run.t + 2.0);
    run.step({ev(EventKind::Move, 1, 3)});
    const double w0 = run.t;
    for (double dt : {0.3, 0.6, 1.0, 1.6}) {
        run.until(w0 + dt);
        if (dt == 0.6) std::printf("walk program at +0.6 s (figure 0): %s\n", describe(run.c.programs().at(0).program).c_str());
        checkFrame(s, run, poser, walk, "walk");
    }
    report("walk", walk);
    std::printf("poser counts: asks %zu ok %zu masked %zu blends %zu noBone %zu clipFails %zu models %zu\n",
                poser.counts().asks, poser.counts().ok, poser.counts().masked, poser.counts().blends,
                poser.counts().noBone, poser.counts().clipFails, poser.counts().models);
    CHECK_EQ(poser.counts().noBone, 0u);
    CHECK_EQ(poser.counts().clipFails, 0u);
    CHECK(poser.counts().memoHits > 0);
    std::printf("memo hits %zu of %zu masked asks\n", poser.counts().memoHits, poser.counts().masked);
}

// The memo: a masked program asked again (another rocket of the figure) is answered bit for bit as a fresh poser
// answers it; a program that differs in one clip time is posed again (no hit).
C5R_TEST(memo_hit_equals_a_fresh_pose) {
    Sam s;
    Run run(s);
    run.until(0.5);
    run.step({ev(EventKind::Fortify, 1)});
    run.until(run.t + 1.2);
    const FigureProgram fp = run.c.programs().at(0);
    CHECK(masked(fp.program));
    const units::MemberArt& m = s.member(fp.member);
    const effects::FigureFrame f = frameOf(s, 0);
    effects::BonePoser warm(*s.files, &s.strings);
    float p0[3], q0[4];
    CHECK(warm.boneWorld(m, fp.program, kRockets[0], f, p0, q0));
    CHECK_EQ(warm.counts().memoHits, 0u);
    for (const char* bone : {kRockets[1], kRockets[2], kRockets[0]}) {
        effects::BonePoser fresh(*s.files, &s.strings);
        float p1[3], q1[4], p2[3], q2[4];
        const size_t h0 = warm.counts().memoHits;
        CHECK(warm.boneWorld(m, fp.program, bone, f, p1, q1));
        CHECK_EQ(warm.counts().memoHits, h0 + 1);
        CHECK(fresh.boneWorld(m, fp.program, bone, f, p2, q2));
        CHECK_EQ(fresh.counts().memoHits, 0u);
        CHECK(std::memcmp(p1, p2, sizeof p1) == 0);
        CHECK(std::memcmp(q1, q2, sizeof q1) == 0);
    }
    PoseProgram later = fp.program;
    later.nodes[0].t += 0.25f;
    const size_t h0 = warm.counts().memoHits;
    float p3[3], q3[4];
    CHECK(warm.boneWorld(m, later, kRockets[0], f, p3, q3));
    CHECK_EQ(warm.counts().memoHits, h0);
    std::printf("memo: three hits bit for bit as a fresh poser; a changed clip time posed again\n");
}

// (3): an unmasked blend of two real clips of the SAM is posed as its dominant side alone, bit for bit.
C5R_TEST(unmasked_blend_poses_as_before) {
    Sam s;
    effects::BonePoser poser(*s.files, &s.strings);
    const units::MemberArt& m = s.member(0);
    std::string idle, fort;
    for (const c5m::ResolvedAnimation& ra : m.files.animations)
        for (int e : ra.ec) {
            if (e == 1000 && idle.empty()) idle = ra.file.name;
            if (e == 1520 && fort.empty()) fort = ra.file.name;
        }
    CHECK(!idle.empty() && !fort.empty());
    for (float w : {0.3f, 0.7f}) {
        PoseProgram p;
        PoseNode a, b, bl;
        a.clip = idle;
        a.ec = 1000;
        a.t = 0.8f;
        b.clip = fort;
        b.ec = 1520;
        b.t = 1.1f;
        bl.kind = PoseNode::Blend;
        bl.a = 0;
        bl.b = 1;
        bl.w = w;
        p.nodes = {a, b, bl};
        PoseProgram one;
        one.nodes = {w < 0.5f ? a : b};
        const effects::FigureFrame f = frameOf(s, 1);
        for (const char* bone : kRockets) {
            float p1[3], q1[4], p2[3], q2[4];
            const size_t bl0 = poser.counts().blends, mk0 = poser.counts().masked;
            CHECK(poser.boneWorld(m, p, bone, f, p1, q1));
            CHECK_EQ(poser.counts().blends, bl0 + 1);
            CHECK_EQ(poser.counts().masked, mk0);
            CHECK(poser.boneWorld(m, one, bone, f, p2, q2));
            CHECK(std::memcmp(p1, p2, sizeof p1) == 0);
            CHECK(std::memcmp(q1, q2, sizeof q1) == 0);
        }
    }
    std::printf("unmasked blend of %s and %s at w 0.3 and 0.7: the dominant side, bit for bit\n", idle.c_str(), fort.c_str());
}

// (4): broken masked programs are refused with a reason.
C5R_TEST(masked_program_refusals) {
    Sam s;
    effects::BonePoser poser(*s.files, &s.strings);
    const units::MemberArt& m = s.member(0);
    const std::string clip = m.files.animations.empty() ? std::string() : m.files.animations[0].file.name;
    CHECK(!clip.empty());
    PoseNode a;
    a.clip = clip;
    a.t = 0.2f;
    PoseNode bl;
    bl.kind = PoseNode::Blend;
    bl.a = 0;
    bl.b = 0;
    bl.w = 1;
    bl.mask = 3;   // no such mask
    PoseProgram p;
    p.nodes = {a, a, bl};
    TrackMaskWeights tm;
    tm.binding = "TrackMaskAIM_LAYER";
    p.masks.push_back(tm);
    const effects::FigureFrame f = frameOf(s, 0);
    float pos[3], q[4];
    std::string why;
    const size_t ok0 = poser.counts().ok;
    CHECK(!poser.boneWorld(m, p, kRockets[0], f, pos, q, &why));
    std::printf("mask out of range: %s\n", why.c_str());
    CHECK(why.find("out of range") != std::string::npos);
    p.nodes[2].mask = 0;
    p.nodes[2].b = 2;   // a blend of itself: not an earlier node
    why.clear();
    CHECK(!poser.boneWorld(m, p, kRockets[0], f, pos, q, &why));
    std::printf("blend of a later node: %s\n", why.c_str());
    CHECK(why.find("not earlier nodes") != std::string::npos);
    CHECK_EQ(poser.counts().ok, ok0);
    p.nodes[2].b = 1;   // well formed again: posed
    CHECK(poser.boneWorld(m, p, kRockets[0], f, pos, q, &why));
    CHECK_EQ(poser.counts().ok, ok0 + 1);
}

// C5R_BONE_POSE_BENCH=N: the per-ask time, pre-0838 rule (the dominant Sample) against 0838's (the masked program), on
// the fortify programs of the three figures over one fortify loop, interleaved rounds with the order turned each round.
struct Stats {
    double mean = 0, sd = 0, med = 0, lo = 0, hi = 0, ci = 0;
};
Stats stats(std::vector<double> v) {
    Stats s;
    const size_t n = v.size();
    for (double x : v) s.mean += x;
    s.mean /= static_cast<double>(n);
    for (double x : v) s.sd += (x - s.mean) * (x - s.mean);
    s.sd = n > 1 ? std::sqrt(s.sd / static_cast<double>(n - 1)) : 0;
    std::sort(v.begin(), v.end());
    s.med = n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    s.lo = v.front();
    s.hi = v.back();
    // t(0.975, df) for df 5..30, else 2.0
    const double t[] = {2.571, 2.447, 2.365, 2.306, 2.262, 2.228, 2.201, 2.179, 2.160, 2.145, 2.131, 2.120, 2.110,
                        2.101, 2.093, 2.086, 2.080, 2.074, 2.069, 2.064, 2.060, 2.056, 2.052, 2.048, 2.045, 2.042};
    const size_t df = n - 1;
    const double tv = df >= 5 && df <= 30 ? t[df - 5] : 2.0;
    s.ci = tv * s.sd / std::sqrt(static_cast<double>(n));
    return s;
}

C5R_TEST(bench_per_ask) {
    const char* e = std::getenv("C5R_BONE_POSE_BENCH");
    if (!e) {
        std::printf("bench: C5R_BONE_POSE_BENCH not set, not run\n");
        return;
    }
    const int rounds = std::max(6, std::atoi(e));
    Sam s;
    Run run(s);
    run.until(1.0);
    run.step({ev(EventKind::Fortify, 1)});
    struct Ask {
        const units::MemberArt* m;
        PoseProgram after, before;
        effects::FigureFrame f;
    };
    std::vector<Ask> asks;
    const double f0 = run.t;
    while (run.t < f0 + 3.0) {
        run.step();
        for (const FigureProgram& fp : run.c.programs()) {
            Ask a;
            a.m = &s.member(fp.member);
            a.after = fp.program;
            a.before = dominantOnly(fp.program);
            a.f = frameOf(s, fp.figure);
            asks.push_back(a);
        }
    }
    effects::BonePoser poser(*s.files, &s.strings);
    float pos[3], q[4];
    for (const Ask& a : asks)   // warm the model and clip caches for both rules
        for (const char* bone : kRockets) {
            CHECK(poser.boneWorld(*a.m, a.after, bone, a.f, pos, q));
            CHECK(poser.boneWorld(*a.m, a.before, bone, a.f, pos, q));
        }
    // arms: 0 before (the dominant Sample, three rockets per program), 1 after (the masked program, three rockets per
    // program: one pose and two memo hits, the product's pattern for a SAM figure), 2 after, one rocket per program (every
    // ask a pose: the memo's worst case)
    std::vector<double> arm[3];
    const char* names[3] = {"before (dominant Sample), 3 rockets/program", "after (masked program), 3 rockets/program",
                            "after (masked program), every ask a new program"};
    size_t armHits[3] = {0, 0, 0}, armAsks[3] = {0, 0, 0};
    for (int r = 0; r < rounds; ++r)
        for (int k = 0; k < 3; ++k) {
            const int which = (k + r) % 3;   // the order turned each round
            size_t n = 0;
            const size_t hits0 = poser.counts().memoHits;
            const auto t0 = std::chrono::steady_clock::now();
            if (which == 2) {   // figure by figure: consecutive asks are consecutive frames, so every ask misses the memo
                const size_t nf = 3;
                for (size_t fig = 0; fig < nf; ++fig)
                    for (size_t i = fig; i < asks.size(); i += nf) {
                        poser.boneWorld(*asks[i].m, asks[i].after, kRockets[0], asks[i].f, pos, q);
                        ++n;
                    }
            }
            for (const Ask& a : asks) {
                if (which == 2) break;
                for (const char* bone : kRockets) {
                    poser.boneWorld(*a.m, which == 0 ? a.before : a.after, bone, a.f, pos, q);
                    ++n;
                }
            }
            const double us =
                std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - t0).count() / static_cast<double>(n);
            arm[which].push_back(us);
            armHits[which] += poser.counts().memoHits - hits0;
            armAsks[which] += n;
        }
    for (int k = 0; k < 3; ++k) std::printf("bench: arm %d: %zu asks, %zu memo hits\n", k, armAsks[k], armHits[k]);
    std::printf("bench: %zu programs (3 figures x %zu frames of the fortify clip), %d interleaved rounds per arm, order "
                "turned each round\n",
                asks.size(), asks.size() / 3, rounds);
    Stats st[3];
    for (int k = 0; k < 3; ++k) {
        st[k] = stats(arm[k]);
        std::printf("bench: %-46s mean %.2f us/ask sd %.2f median %.2f min %.2f max %.2f 95%% CI +-%.2f\n", names[k],
                    st[k].mean, st[k].sd, st[k].med, st[k].lo, st[k].hi, st[k].ci);
    }
    for (int k = 1; k < 3; ++k) {
        const double diff = st[k].mean - st[0].mean;
        const double se = std::sqrt(st[0].sd * st[0].sd / arm[0].size() + st[k].sd * st[k].sd / arm[k].size());
        std::printf("bench: arm %d - arm 0: %+.2f us/ask (95%% CI %.2f..%.2f, Welch); smallest detectable about %.2f us\n", k,
                    diff, diff - 2.0 * se, diff + 2.0 * se, 2.8 * se);
    }
}

}  // namespace

C5R_TEST_MAIN
