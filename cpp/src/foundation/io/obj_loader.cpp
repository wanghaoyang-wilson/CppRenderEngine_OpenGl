// ============================================================
//  PyRecT3D — obj_loader.cpp
//  OBJ 模型加载 + 材质(MTL) 加载
//  支持：v / vn / vt / f（任意多边形，扇形三角化；负索引）
//        usemtl / mtllib（从 obj 同目录读取 .mtl，解析 newmtl/Kd/Ks/Ns/map_Kd）
// ============================================================
#include <PyRecT3D/io.h>
#include <fstream>
#include <sstream>
#include <cstring>
#include <unordered_map>

namespace pyrect3d {

namespace {

struct VertexKey {
    int v, t, n;
    bool operator==(const VertexKey& o) const { return v == o.v && t == o.t && n == o.n; }
};
struct VertexKeyHash {
    size_t operator()(const VertexKey& k) const {
        return (size_t)k.v * 73856093u ^ (size_t)k.t * 19349663u ^ (size_t)k.n * 83492791u;
    }
};

// 解析 "v/vt/vn" 或 "v//vn" 或 "v"（含负索引：相对当前顶点数计数）
bool parseFaceVertex(const std::string& tok, int vCount, int tCount, int nCount,
                     int& vi, int& ti, int& ni) {
    vi = ti = ni = -1;
    if (tok.empty()) return false;
    std::stringstream ss(tok);
    std::string a, b, c;
    std::getline(ss, a, '/');
    std::getline(ss, b, '/');
    std::getline(ss, c, '/');
    auto resolve = [](const std::string& s, int count) -> int {
        if (s.empty()) return -1;
        int idx = std::atoi(s.c_str());
        if (idx > 0) return idx - 1;
        if (idx < 0) return count + idx;
        return -1;
    };
    vi = resolve(a, vCount);
    ti = resolve(b, tCount);
    ni = resolve(c, nCount);
    return vi >= 0 && vi < vCount;
}

void parseMtlFile(const std::string& path, std::vector<Material>& out) {
    std::ifstream f(path);
    if (!f) return;
    Material cur;
    bool have = false;
    std::string line;
    while (std::getline(f, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "newmtl") {
            if (have) out.push_back(cur);
            cur = Material();
            ls >> cur.name;
            have = true;
        } else if (tag == "Kd") {
            ls >> cur.diffuseColor.x >> cur.diffuseColor.y >> cur.diffuseColor.z;
        } else if (tag == "Ks") {
            ls >> cur.specularColor.x >> cur.specularColor.y >> cur.specularColor.z;
        } else if (tag == "Ns") {
            ls >> cur.shininess;
        } else if (tag == "map_Kd") {
            ls >> cur.diffuseTex;
            cur.hasTexture = !cur.diffuseTex.empty();
        }
    }
    if (have) out.push_back(cur);
}

} // namespace

// 简单的 OBJ 解析：支持 v / vn / vt / f / usemtl / mtllib
bool ObjLoader::load(const std::string& objPath, ObjModel& out) {
    std::ifstream f(objPath);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();

    // 预扫描 mtllib，拿到相对 obj 所在目录的材质文件路径
    std::vector<std::string> mtlNames;
    {
        std::istringstream scan(ss.str());
        std::string line;
        while (std::getline(scan, line)) {
            std::istringstream ls(line);
            std::string tag, name;
            ls >> tag;
            if (tag == "mtllib") {
                while (ls >> name) mtlNames.push_back(name);
            }
        }
    }

    if (!loadFromMemory(ss.str(), out)) return false;

    if (!mtlNames.empty()) {
        size_t slash = objPath.find_last_of("/\\");
        std::string dir = (slash == std::string::npos) ? std::string() : objPath.substr(0, slash + 1);
        std::vector<Material> mats;
        for (const auto& name : mtlNames) parseMtlFile(dir + name, mats);
        if (!mats.empty()) out.materials = mats;
    }
    return true;
}

bool ObjLoader::loadFromMemory(const std::string& objContent, ObjModel& out) {
    out = ObjModel();
    std::istringstream ss(objContent);
    std::string line;

    std::vector<Vec3> positions, normals;
    std::vector<Vec2> uvs;

    struct FaceVert { std::string v, t, n; };
    std::vector<std::vector<FaceVert>> faces;   // 每个面按顺序保存顶点
    std::vector<std::string> faceMaterial;      // 每个面使用的材质名

    std::string curMat;
    std::string objName;

    while (std::getline(ss, line)) {
        if (line.empty() || line[0] == '#') continue;
        std::istringstream ls(line);
        std::string tag;
        ls >> tag;
        if (tag == "v") {
            float x=0,y=0,z=0; ls >> x >> y >> z;
            positions.push_back(Vec3(x,y,z));
        } else if (tag == "vn") {
            float x=0,y=0,z=0; ls >> x >> y >> z;
            normals.push_back(Vec3(x,y,z));
        } else if (tag == "vt") {
            float u=0,v=0; ls >> u >> v;
            uvs.push_back(Vec2(u,v));
        } else if (tag == "f") {
            std::vector<FaceVert> fv;
            std::string tok;
            while (ls >> tok) {
                std::istringstream ts(tok);
                std::string a, b, c;
                std::getline(ts, a, '/');
                std::getline(ts, b, '/');
                std::getline(ts, c, '/');
                fv.push_back({ a, b, c });
            }
            if (fv.size() >= 3) {
                faces.push_back(std::move(fv));
                faceMaterial.push_back(curMat);
            }
        } else if (tag == "usemtl") {
            ls >> curMat;
        } else if (tag == "o") {
            ls >> objName;
        }
    }

    if (faces.empty()) return false;
    out.name = objName;

    // 构建去重顶点表（v/t/n 组合唯一 → 一个顶点）
    std::unordered_map<VertexKey, unsigned int, VertexKeyHash> vmap;
    bool anyUv = false, anyNormal = false;

    for (size_t fi = 0; fi < faces.size(); ++fi) {
        const auto& fv = faces[fi];
        std::vector<unsigned int> idx;
        idx.reserve(fv.size());

        for (const auto& f : fv) {
            int vi=-1, ti=-1, ni=-1;
            if (!parseFaceVertex(f.v + "/" + f.t + "/" + f.n,
                                 (int)positions.size(), (int)uvs.size(), (int)normals.size(),
                                 vi, ti, ni)) {
                continue;
            }
            VertexKey key{ vi, ti, ni };
            auto it = vmap.find(key);
            unsigned int outIndex;
            if (it != vmap.end()) {
                outIndex = it->second;
            } else {
                outIndex = (unsigned int)(out.mesh.positions.size() / 3);
                vmap[key] = outIndex;
                Vec3 p = positions[vi];
                out.mesh.positions.push_back(p.x);
                out.mesh.positions.push_back(p.y);
                out.mesh.positions.push_back(p.z);
                if (ni >= 0 && ni < (int)normals.size()) {
                    anyNormal = true;
                    Vec3 n = normals[ni];
                    out.mesh.normals.push_back(n.x);
                    out.mesh.normals.push_back(n.y);
                    out.mesh.normals.push_back(n.z);
                } else {
                    anyNormal = false;
                    out.mesh.normals.push_back(0.f);
                    out.mesh.normals.push_back(0.f);
                    out.mesh.normals.push_back(1.f);
                }
                if (ti >= 0 && ti < (int)uvs.size()) {
                    anyUv = true;
                    Vec2 t = uvs[ti];
                    out.mesh.uvs.push_back(t.x);
                    out.mesh.uvs.push_back(t.y);
                } else {
                    out.mesh.uvs.push_back(0.f);
                    out.mesh.uvs.push_back(0.f);
                }
            }
            idx.push_back(outIndex);
        }

        if (idx.size() < 3) continue;

        // 扇形三角化：v0, vi, vi+1
        for (size_t k = 1; k + 1 < idx.size(); ++k) {
            out.mesh.indices.push_back(idx[0]);
            out.mesh.indices.push_back(idx[k]);
            out.mesh.indices.push_back(idx[k + 1]);
        }
    }

    (void)anyUv; (void)anyNormal; (void)faceMaterial;

    // 若没有 usemtl，至少给一个默认材质
    if (out.materials.empty()) {
        Material def;
        def.name = "default";
        out.materials.push_back(def);
    }
    return !out.mesh.positions.empty();
}

} // namespace pyrect3d
