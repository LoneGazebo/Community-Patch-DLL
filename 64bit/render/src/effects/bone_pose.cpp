// render/src/effects/bone_pose.cpp - a figure's trigger bone in world units (epic 0042, ticket 4728; c5r/effects/bone_pose.h).
// Own code, GPL-3.0-or-later. Written from the knowledge base only (D83).
#include "c5r/effects/bone_pose.h"

#include <cctype>
#include <cmath>
#include <cstring>
#include <vector>

#include "c5models/anim.h"
#include "c5models/gr2.h"
#include "c5r/effects/projectile.h"
#include "c5r/unitanim/controller_pose.h"

namespace c5r { namespace effects {

namespace {

using c5m::Mat4;

Mat4 mul4(const Mat4& a, const Mat4& b) {
    Mat4 r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float s = 0;
            for (int k = 0; k < 4; ++k) s += a[i * 4 + k] * b[k * 4 + j];
            r[i * 4 + j] = s;
        }
    return r;
}

Mat4 fromBasis(const float m[9]) {
    Mat4 r{};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) r[i * 4 + j] = m[i * 3 + j];
    r[15] = 1;
    return r;
}

bool inv3(const double a[9], double out[9]) {
    const double det = a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) +
                       a[2] * (a[3] * a[7] - a[4] * a[6]);
    if (!(std::fabs(det) > 1e-9)) return false;
    const double id = 1.0 / det;
    out[0] = (a[4] * a[8] - a[5] * a[7]) * id;
    out[1] = (a[2] * a[7] - a[1] * a[8]) * id;
    out[2] = (a[1] * a[5] - a[2] * a[4]) * id;
    out[3] = (a[5] * a[6] - a[3] * a[8]) * id;
    out[4] = (a[0] * a[8] - a[2] * a[6]) * id;
    out[5] = (a[2] * a[3] - a[0] * a[5]) * id;
    out[6] = (a[3] * a[7] - a[4] * a[6]) * id;
    out[7] = (a[1] * a[6] - a[0] * a[7]) * id;
    out[8] = (a[0] * a[4] - a[1] * a[3]) * id;
    return true;
}

bool sameNoCase(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
        if (std::tolower(static_cast<unsigned char>(a[i])) != std::tolower(static_cast<unsigned char>(b[i]))) return false;
    return true;
}

// The Sample node a program is posed with: from the last node, at each blend the side of the larger weight.
const unitanim::PoseNode* dominant(const unitanim::PoseProgram& prog, bool& blended) {
    blended = false;
    if (prog.nodes.empty()) return nullptr;
    int32_t i = static_cast<int32_t>(prog.nodes.size()) - 1;
    for (size_t guard = 0; guard <= prog.nodes.size(); ++guard) {
        const unitanim::PoseNode& n = prog.nodes[static_cast<size_t>(i)];
        if (n.kind == unitanim::PoseNode::Sample) return &n;
        blended = true;
        const int32_t next = n.w < 0.5f ? n.a : n.b;
        if (next < 0 || next >= i) return nullptr;   // a node names an earlier node only
        i = next;
    }
    return nullptr;
}

// 0838: true when some Blend node of the program names a track mask (mask >= 0). Such a program is posed by the unit
// module's whole-program rule (programWorld below); every other program keeps dominant()'s one Sample, bit for bit.
bool hasMaskedBlend(const unitanim::PoseProgram& prog) {
    for (const unitanim::PoseNode& n : prog.nodes)
        if (n.kind == unitanim::PoseNode::Blend && n.mask >= 0) return true;
    return false;
}

// ---- 0838: a mirror of the unit module's program pose (render/src/units/pose.cpp, as of main 32b1cb33d: BonePose and
// blendBone lines 354-389, checkProgram 391-418, programWorld 420-490; those are file-local there and pose.cpp is not
// in 0838's touches, lead-0673 #19352 answer). The same float operations in the same order; test_bone_pose.cpp pins
// this mirror's bone matrices equal to the module's drawn rows (poseFigureProgram) on the mobile SAM's real art.
struct BoneLocal {
    bool rest = true;
    float p[3] = {0, 0, 0};
    float q[4] = {0, 0, 0, 1};
    float ss[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};
};

bool sameBasis(const units::Basis& a, const units::Basis& b) {
    if (a.identity || b.identity) return a.identity == b.identity;
    for (int i = 0; i < 9; ++i)
        if (a.m[i] != b.m[i]) return false;
    return true;
}

void restOf(const c5m::Bone& b, BoneLocal& o) {
    o.rest = false;
    for (int i = 0; i < 3; ++i) o.p[i] = b.local.translation[i];
    for (int i = 0; i < 4; ++i) o.q[i] = b.local.rotation[i];
    for (int i = 0; i < 9; ++i) o.ss[i] = b.local.scale_shear[i];
}

void blendBone(const BoneLocal& a, const BoneLocal& b, float w, BoneLocal& o) {
    o.rest = false;
    for (int i = 0; i < 3; ++i) o.p[i] = a.p[i] + (b.p[i] - a.p[i]) * w;
    for (int i = 0; i < 9; ++i) o.ss[i] = a.ss[i] + (b.ss[i] - a.ss[i]) * w;
    const float d = a.q[0] * b.q[0] + a.q[1] * b.q[1] + a.q[2] * b.q[2] + a.q[3] * b.q[3];
    const float sb = d < 0 ? -1.0f : 1.0f;
    float q[4], n = 0;
    for (int i = 0; i < 4; ++i) {
        q[i] = a.q[i] * (1.0f - w) + sb * b.q[i] * w;
        n += q[i] * q[i];
    }
    n = std::sqrt(n);
    for (int i = 0; i < 4; ++i) o.q[i] = n > 0 ? q[i] / n : a.q[i];
}

// checkProgram's node checks (scale, yaw and T are the caller's, checked in boneWorld); "" when well formed.
std::string programProblem(const unitanim::PoseProgram& prog) {
    for (size_t k = 0; k < prog.nodes.size(); ++k) {
        const unitanim::PoseNode& n = prog.nodes[k];
        const std::string at = "program node " + std::to_string(k);
        if (n.kind == unitanim::PoseNode::Sample) {
            if (!std::isfinite(n.t)) return at + ": t not finite";
            continue;
        }
        if (n.a < 0 || n.b < 0 || static_cast<size_t>(n.a) >= k || static_cast<size_t>(n.b) >= k)
            return at + ": blend of nodes that are not earlier nodes";
        if (!std::isfinite(n.w)) return at + ": weight not finite";
        if (n.mask >= 0) {
            if (static_cast<size_t>(n.mask) >= prog.masks.size())
                return at + ": mask " + std::to_string(n.mask) + " out of range";
            const unitanim::TrackMaskWeights& m = prog.masks[static_cast<size_t>(n.mask)];
            if (!m.binding.empty() && m.bones.empty()) return at + ": track mask " + m.binding + " not resolved to bones";
            if (m.bones.size() != m.weights.size()) return at + ": track mask bones and weights differ in count";
        }
    }
    return std::string();
}

// programWorld: skeleton s's world transforms from a checked program with resolved masks.
units::PoseStatus programWorld(units::ClipCache& cache, const units::PoseModel& pm, const unitanim::PoseProgram& prog,
                               int32_t s, std::vector<Mat4>& world) {
    auto bad = [&](const std::string& msg) {
        units::PoseStatus st;
        st.code = units::PoseErr::BadModel;
        st.msg = pm.key + ": " + msg;
        return st;
    };
    const c5m::Skeleton& sk = pm.skeletons[static_cast<size_t>(s)];
    const size_t nb = sk.bones.size();
    std::vector<std::vector<BoneLocal>> poses(prog.nodes.size());
    std::vector<units::Basis> bases(prog.nodes.size());
    for (size_t k = 0; k < prog.nodes.size(); ++k) {
        const unitanim::PoseNode& n = prog.nodes[k];
        std::vector<BoneLocal>& P = poses[k];
        P.resize(nb);
        if (n.kind == unitanim::PoseNode::Sample) {
            const units::CachedClip* cc = nullptr;
            units::PoseStatus st = cache.get(pm, n.clip, static_cast<uint32_t>(s), cc);
            if (!st.ok()) return st;
            if (!cc) return bad("clip " + n.clip + ": no binding");
            bases[k] = cc->basis;
            const float tc = c5m::clip_time(n.t, cc->duration, false);
            for (size_t b = 0; b < nb; ++b) {
                const int32_t ti = b < cc->bound.bone_track.size() ? cc->bound.bone_track[b] : -1;
                if (ti < 0) continue;   // rest
                const c5m::ClipTrack& tr = cc->bound.tracks[static_cast<size_t>(ti)];
                P[b].rest = false;
                c5m::eval_curve(tr.position, tc, false, P[b].p);
                c5m::eval_curve(tr.orientation, tc, true, P[b].q);
                c5m::eval_curve(tr.scale_shear, tc, false, P[b].ss);
            }
            continue;
        }
        const std::vector<BoneLocal>& A = poses[static_cast<size_t>(n.a)];
        const std::vector<BoneLocal>& B = poses[static_cast<size_t>(n.b)];
        if (!sameBasis(bases[static_cast<size_t>(n.a)], bases[static_cast<size_t>(n.b)]))
            return bad("program node " + std::to_string(k) + ": blend of clips in different file bases");
        bases[k] = bases[static_cast<size_t>(n.a)];
        const unitanim::TrackMaskWeights* mask = n.mask >= 0 ? &prog.masks[static_cast<size_t>(n.mask)] : nullptr;
        for (size_t b = 0; b < nb; ++b) {
            if (A[b].rest && B[b].rest) continue;
            float m = 1;
            if (mask) {
                m = mask->default_weight;
                for (size_t j = 0; j < mask->bones.size(); ++j)
                    if (mask->bones[j] == sk.bones[b].name) {
                        m = mask->weights[j];
                        break;
                    }
            }
            BoneLocal ra, rb;
            const BoneLocal* pa = &A[b];
            const BoneLocal* pb = &B[b];
            if (pa->rest || pb->rest) {
                if (!sameBasis(pm.basis, bases[k]))
                    return bad("program node " + std::to_string(k) + ": a rest bone and a clip in different file bases");
                if (pa->rest) { restOf(sk.bones[b], ra); pa = &ra; }
                if (pb->rest) { restOf(sk.bones[b], rb); pb = &rb; }
            }
            blendBone(*pa, *pb, n.w * m, P[b]);
        }
    }
    const std::vector<BoneLocal>& F = poses.back();
    const units::Basis& fb = bases.back();
    Mat4 cm{}, cmi{};
    const bool conj = !fb.identity;
    if (conj) {
        double a[9], ai[9];
        for (int i = 0; i < 9; ++i) a[i] = fb.m[i];
        inv3(a, ai);   // the clip cache's fileBasis() made sure it is invertible (pose.cpp conjOf)
        float fi[9];
        for (int i = 0; i < 9; ++i) fi[i] = static_cast<float>(ai[i]);
        cm = fromBasis(fb.m);
        cmi = fromBasis(fi);
    }
    std::vector<Mat4> local(nb);
    for (size_t b = 0; b < nb; ++b) {
        if (F[b].rest) {
            local[b] = pm.rest[static_cast<size_t>(s)][b];
            continue;
        }
        const Mat4 l = c5m::compose_transform(F[b].p, F[b].q, F[b].ss);
        local[b] = conj ? mul4(mul4(cm, l), cmi) : l;
    }
    c5m::AnimError ae;
    if (!c5m::world_from_local(sk, local, world, &ae)) return bad(std::string(c5m::anim_err_name(ae.code)) + ": " + ae.what);
    return units::PoseStatus();
}

bool sameBits(float a, float b) { return std::memcmp(&a, &b, sizeof a) == 0; }

// Two programs that pose alike (every field the pose reads, floats by bits; pose.cpp samePrograms' rule).
bool samePrograms(const unitanim::PoseProgram& a, const unitanim::PoseProgram& b) {
    if (a.nodes.size() != b.nodes.size() || a.masks.size() != b.masks.size()) return false;
    for (size_t k = 0; k < a.nodes.size(); ++k) {
        const unitanim::PoseNode& x = a.nodes[k];
        const unitanim::PoseNode& y = b.nodes[k];
        if (x.kind != y.kind || x.clip != y.clip || x.ec != y.ec || !sameBits(x.t, y.t) || x.a != y.a || x.b != y.b ||
            !sameBits(x.w, y.w) || x.mask != y.mask)
            return false;
    }
    for (size_t k = 0; k < a.masks.size(); ++k) {
        const unitanim::TrackMaskWeights& x = a.masks[k];
        const unitanim::TrackMaskWeights& y = b.masks[k];
        if (x.binding != y.binding || !sameBits(x.default_weight, y.default_weight) || x.bones != y.bones ||
            x.weights.size() != y.weights.size() || !sameBits(x.target_weight, y.target_weight))
            return false;
        for (size_t j = 0; j < x.weights.size(); ++j)
            if (!sameBits(x.weights[j], y.weights[j])) return false;
    }
    return true;
}

}  // namespace

BonePoser::BonePoser(c5m::FileProvider& files, const c5m::StringDatabase* strings)
    : files_(files), strings_(strings), cache_(units::clipLoaderFromProvider(files, strings)) {}

const units::PoseModel* BonePoser::model(const units::MemberArt& m, std::string& why) {
    const std::string gr2 = c5m::basename_lower(m.files.mesh.name);
    const std::string key = gr2 + "|" + c5m::basename_lower(m.files.fxsxml.name);
    auto it = models_.find(key);
    if (it != models_.end()) return it->second.get();
    auto f = failed_.find(key);
    if (f != failed_.end()) {
        why = f->second;
        return nullptr;
    }
    ++counts_.modelFails;   // taken back below on success
    c5m::Bytes b;
    if (gr2.empty() || !files_.read(gr2, b, nullptr)) {
        why = failed_[key] = key + ": the member's .gr2 is in no source";
        return nullptr;
    }
    c5m::FileInfo info;
    c5m::Error e;
    if (!c5m::read_gr2(b.data(), b.size(), strings_, info, &e)) {
        why = failed_[key] = key + ": " + e.what;
        return nullptr;
    }
    std::vector<c5m::FxsAnimation> anims;
    for (const c5m::ResolvedAnimation& ra : m.files.animations) {
        c5m::FxsAnimation fa;
        fa.file = ra.file.name;
        fa.ec_text = ra.ec_text;
        fa.ec = ra.ec;
        fa.name = ra.name;
        anims.push_back(std::move(fa));
    }
    std::unique_ptr<units::PoseModel> pm(new units::PoseModel());
    const units::PoseStatus st = units::buildPoseModel(info, anims, key, *pm);
    if (!st.ok()) {
        why = failed_[key] = st.str();
        return nullptr;
    }
    --counts_.modelFails;
    ++counts_.models;
    const units::PoseModel* out = pm.get();
    models_[key] = std::move(pm);
    // 0838: the skeletons alone, for resolveTrackMasks (it reads FileInfo::skeletons only; no mesh data is kept)
    std::unique_ptr<c5m::FileInfo> sk(new c5m::FileInfo());
    sk->skeletons = std::move(info.skeletons);
    skeletons_[out] = std::move(sk);
    return out;
}

bool BonePoser::boneWorld(const units::MemberArt& m, const unitanim::PoseProgram& prog, const std::string& bone,
                          const FigureFrame& f, float pos[3], float orient[4], std::string* why) {
    ++counts_.asks;
    std::string w;
    auto refuse = [&](const std::string& text) {
        if (why) *why = text;
        return false;
    };
    if (!std::isfinite(f.x) || !std::isfinite(f.y) || !std::isfinite(f.z) || !std::isfinite(f.yaw))
        return refuse("bone " + bone + ": the figure's frame is not finite");
    bool blended = false;
    const bool masked = hasMaskedBlend(prog);   // 0838: posed as the unit module draws it
    const unitanim::PoseNode* n = masked ? nullptr : dominant(prog, blended);
    if (masked) {
        ++counts_.masked;
    } else {
        if (!n || !std::isfinite(n->t)) return refuse("bone " + bone + ": an empty or broken pose program");
        if (blended) ++counts_.blends;
    }
    const units::PoseModel* pm = model(m, w);
    if (!pm) return refuse(w);
    // the skeleton that has the bone (the first, in file order)
    int32_t s = -1, bi = -1;
    for (size_t k = 0; k < pm->skeletons.size() && bi < 0; ++k)
        for (size_t j = 0; j < pm->skeletons[k].bones.size(); ++j)
            if (sameNoCase(pm->skeletons[k].bones[j].name, bone)) {
                s = static_cast<int32_t>(k);
                bi = static_cast<int32_t>(j);
                break;
            }
    if (bi < 0) {
        ++counts_.noBone;
        return refuse(pm->key + ": no bone " + bone);
    }
    const c5m::Skeleton& sk = pm->skeletons[static_cast<size_t>(s)];
    std::vector<Mat4> world;
    if (masked) {
        // 0838: a figure's props ask one program for several bones (the SAM's three rockets): the skeleton's world of
        // the last few (model, skeleton, program) asks is kept, so the program is posed once for them
        for (const WorldMemo& mm : memo_)
            if (mm.pm == pm && mm.skeleton == s && samePrograms(mm.prog, prog) && static_cast<size_t>(bi) < mm.world.size()) {
                ++counts_.memoHits;
                return place(mm.world[static_cast<size_t>(bi)], f, pm->key, bone, pos, orient, why);
            }
        // the masks resolved for the bone's skeleton as the controller's PoseSource resolves them for the drawn
        // mesh (controller_pose.cpp ControllerPose::rows: resolveTrackMasks, 0617's rule), then the whole program
        auto sit = skeletons_.find(pm);
        if (sit == skeletons_.end()) {
            ++counts_.clipFails;
            return refuse(pm->key + ": the model's skeletons are not kept");
        }
        unitanim::PoseProgram resolved = prog;
        const unitanim::AnimStatus ms = unitanim::resolveTrackMasks(*sit->second, s, resolved);
        if (!ms.ok()) {
            ++counts_.clipFails;
            return refuse(pm->key + ": bone " + bone + ": " + unitanim::name(ms.code) + ": " + ms.text);
        }
        const std::string pp = programProblem(resolved);
        if (!pp.empty()) return refuse(pm->key + ": bone " + bone + ": " + pp);
        const units::PoseStatus ps = programWorld(cache_, *pm, resolved, s, world);
        if (!ps.ok() || static_cast<size_t>(bi) >= world.size()) {
            ++counts_.clipFails;
            return refuse(ps.ok() ? pm->key + ": bone " + bone + ": no world transform" : ps.str());
        }
        WorldMemo& mm = memo_[memoNext_];
        memoNext_ = (memoNext_ + 1) % kWorldMemo;
        mm.pm = pm;
        mm.skeleton = s;
        mm.prog = prog;
        mm.world = std::move(world);
        return place(mm.world[static_cast<size_t>(bi)], f, pm->key, bone, pos, orient, why);
    }
    const units::CachedClip* cc = nullptr;
    const units::PoseStatus cs = cache_.get(*pm, n->clip, static_cast<uint32_t>(s), cc);
    if (!cs.ok() || !cc) {
        ++counts_.clipFails;
        return refuse(cs.str());
    }
    // the unit module's sampling (pose.cpp sampleWorld): tracks in the clip's basis brought to the stock unit basis; the
    // controller has wrapped or clamped t already (a program's Sample is clamped, as rowsProgram does)
    bool conj = !cc->basis.identity;
    Mat4 cm{}, cmi{};
    if (conj) {
        double a[9], ai[9];
        for (int i = 0; i < 9; ++i) a[i] = cc->basis.m[i];
        if (!inv3(a, ai)) {
            ++counts_.clipFails;
            return refuse(pm->key + ": clip " + n->clip + ": its basis is not invertible");
        }
        float fi[9];
        for (int i = 0; i < 9; ++i) fi[i] = static_cast<float>(ai[i]);
        cm = fromBasis(cc->basis.m);
        cmi = fromBasis(fi);
    }
    const float tc = c5m::clip_time(n->t, cc->duration, false);
    std::vector<Mat4> local(sk.bones.size());
    for (size_t b = 0; b < sk.bones.size(); ++b) {
        const int32_t ti = b < cc->bound.bone_track.size() ? cc->bound.bone_track[b] : -1;
        if (ti < 0) {
            local[b] = pm->rest[static_cast<size_t>(s)][b];
            continue;
        }
        const c5m::ClipTrack& tr = cc->bound.tracks[static_cast<size_t>(ti)];
        float p[3], q[4], ss[9];
        c5m::eval_curve(tr.position, tc, false, p);
        c5m::eval_curve(tr.orientation, tc, true, q);
        c5m::eval_curve(tr.scale_shear, tc, false, ss);
        const Mat4 l = c5m::compose_transform(p, q, ss);
        local[b] = conj ? mul4(mul4(cm, l), cmi) : l;
    }
    c5m::AnimError ae;
    if (!c5m::world_from_local(sk, local, world, &ae) || static_cast<size_t>(bi) >= world.size()) {
        ++counts_.clipFails;
        return refuse(pm->key + ": " + c5m::anim_err_name(ae.code) + ": " + ae.what);
    }
    return place(world[static_cast<size_t>(bi)], f, pm->key, bone, pos, orient, why);
}

bool BonePoser::place(const c5m::Mat4& W, const FigureFrame& f, const std::string& key, const std::string& bone,
                      float pos[3], float orient[4], std::string* why) {
    // W: the bone's world transform in the model, column convention, row-major: W[r * 4 + c]
    auto refuse = [&](const std::string& text) {
        if (why) *why = text;
        return false;
    };
    const float sc = std::isfinite(f.scale) && f.scale > 0 ? f.scale : 1.0f;
    const float c = std::cos(f.yaw), sn = std::sin(f.yaw);
    const float Rz[9] = {c, -sn, 0, sn, c, 0, 0, 0, 1};
    // the point: s Rz p + T (the palette's rule)
    for (int r = 0; r < 3; ++r) {
        float v = 0;
        for (int j = 0; j < 3; ++j) v += Rz[r * 3 + j] * W[j * 4 + 3];
        pos[r] = sc * v;
    }
    pos[0] += f.x;
    pos[1] += f.y;
    pos[2] += f.z;
    // the orientation: Rz R with R's columns normalised
    float R[9];
    for (int col = 0; col < 3; ++col) {
        float l = 0;
        for (int r = 0; r < 3; ++r) l += W[r * 4 + col] * W[r * 4 + col];
        l = std::sqrt(l);
        for (int r = 0; r < 3; ++r) R[r * 3 + col] = l > 1e-12f ? W[r * 4 + col] / l : (r == col ? 1.0f : 0.0f);
    }
    float G[9];
    for (int r = 0; r < 3; ++r)
        for (int col = 0; col < 3; ++col) {
            float v = 0;
            for (int j = 0; j < 3; ++j) v += Rz[r * 3 + j] * R[j * 3 + col];
            G[r * 3 + col] = v;
        }
    // rotationQuaternion takes the row-vector form (rows = the axes): M = G^T
    M4 M;
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) M.m[i * 4 + j] = G[j * 3 + i];
    rotationQuaternion(M, orient);
    for (int k = 0; k < 3; ++k)
        if (!std::isfinite(pos[k])) return refuse(key + ": bone " + bone + ": not finite");
    for (int k = 0; k < 4; ++k)
        if (!std::isfinite(orient[k])) return refuse(key + ": bone " + bone + ": not finite");
    ++counts_.ok;
    return true;
}

}}  // namespace c5r::effects
