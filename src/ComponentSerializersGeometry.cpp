#include "ComponentSerializers.h"
#include "ComponentSerializersDetail.h"

#include "core/TypeJson.h"
#include "AddSerializer.h"
#include "CAnchor.h"
#include "CArc.h"
#include "CAssetRef.h"
#include "CCamera.h"
#include "CCurve.h"
#include "CDrawStyle.h"
#include "CEdgeSelection.h"
#include "CEllipse.h"
#include "CFaceSelection.h"
#include "CFontFace.h"
#include "CGroup.h"
#include "CGuide.h"
#include "CImageFit.h"
#include "CIndexedAtlas.h"
#include "CInstance.h"
#include "CLayer.h"
#include "CLight.h"
#include "CLine.h"
#include "CMesh.h"
#include "CNurbsSurface.h"
#include "COrbitDrive.h"
#include "CPaintClip.h"
#include "CPaintFilter.h"
#include "CPaintFilterStep.h"
#include "CPaintLibrary.h"
#include "CPaintMarker.h"
#include "CPaintMarkers.h"
#include "CPaintMask.h"
#include "CPaintOrder.h"
#include "CPaintPattern.h"
#include "CPalette.h"
#include "CPath.h"
#include "CPolygon.h"
#include "CRectangle.h"
#include "CRegularPolygon.h"
#include "CRelationship.h"
#include "CRenderBlend.h"
#include "CRenderEnvironment.h"
#include "CRenderMaterial.h"
#include "CRenderVisibility.h"
#include "CRing.h"
#include "CSelectable.h"
#include "CSpatialFrame.h"
#include "CSpline.h"
#include "CSpline3d.h"
#include "CStar.h"
#include "CTags.h"
#include "CText.h"
#include "CTextPath.h"
#include "CTransform.h"
#include "CUiPanel.h"
#include "EntityIdRemap.h"
#include "MeshEdge.h"
#include "MeshFaces.h"
#include "PathEllipticArc.h"
#include "ProjectJson.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace rigkit {
namespace {

using project::entityIdFromString;
using project::EntityIdMap;
using project::entityIdString;
using project::ordered_json;

bool serializeTransform(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CTransform>(e)) {
		return false;
	}
	const auto& t = reg.get<ecs::CTransform>(e);
	j["position"] = vec3ToJson(t.position);
	j["rotation"] = quatToJson(t.rotation);
	j["scale"] = vec3ToJson(t.scale);
	if (t.shear != glm::vec3(0.0f)) {
		j["shear"] = vec3ToJson(t.shear); // Optional in the schema - absent = none.
	}
	// Omit editor euler and derived world matrix.
	return true;
}

bool deserializeTransform(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CTransform t;
	if (j.contains("position")) {
		t.position = vec3FromJson(j["position"], t.position);
	}
	if (j.contains("scale")) {
		t.scale = vec3FromJson(j["scale"], t.scale);
	}
	if (j.contains("shear")) {
		t.shear = vec3FromJson(j["shear"], t.shear);
	}
	if (j.contains("rotation")) {
		t.setRotationQuat(quatFromJson(j["rotation"], t.rotation));
	}
	t.world = glm::mat4(1.0f);
	reg.emplace_or_replace<ecs::CTransform>(e, t);
	return true;
}

// Field names below are the Contract's own; the writer keys each blob by schema id.

bool serializeRectangle(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRectangle>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRectangle>(e);
	j["x"] = s.x;
	j["y"] = s.y;
	j["width"] = s.width;
	j["height"] = s.height;
	j["cornerRadius"] = s.cornerRadius;
	return true;
}

bool deserializeRectangle(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRectangle s;
	s.x = j.value("x", s.x);
	s.y = j.value("y", s.y);
	s.width = j.value("width", s.width);
	s.height = j.value("height", s.height);
	s.cornerRadius = j.value("cornerRadius", s.cornerRadius);
	reg.emplace_or_replace<ecs::CRectangle>(e, s);
	return true;
}

bool serializeEllipse(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CEllipse>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CEllipse>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["rx"] = s.rx;
	j["ry"] = s.ry;
	return true;
}

bool deserializeEllipse(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CEllipse s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.rx = j.value("rx", s.rx);
	s.ry = j.value("ry", s.ry);
	reg.emplace_or_replace<ecs::CEllipse>(e, s);
	return true;
}

bool serializeLine(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CLine>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CLine>(e);
	j["x1"] = s.x1;
	j["y1"] = s.y1;
	j["x2"] = s.x2;
	j["y2"] = s.y2;
	return true;
}

bool deserializeLine(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CLine s;
	s.x1 = j.value("x1", s.x1);
	s.y1 = j.value("y1", s.y1);
	s.x2 = j.value("x2", s.x2);
	s.y2 = j.value("y2", s.y2);
	reg.emplace_or_replace<ecs::CLine>(e, s);
	return true;
}

bool serializePolygon(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CPolygon>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CPolygon>(e);
	auto points = ordered_json::array();
	for (const auto& p : s.points) {
		points.push_back(vec2ToJson(p));
	}
	j["points"] = std::move(points);
	j["closed"] = s.closed;
	return true;
}

bool deserializePolygon(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CPolygon s;
	if (auto it = j.find("points"); it != j.end() && it->is_array()) {
		s.points.reserve(it->size());
		for (const auto& p : *it) {
			s.points.push_back(vec2FromJson(p));
		}
	}
	s.closed = j.value("closed", s.closed);
	reg.emplace_or_replace<ecs::CPolygon>(e, std::move(s));
	return true;
}

bool serializeRegularPolygon(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRegularPolygon>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRegularPolygon>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["radius"] = s.radius;
	j["sides"] = s.sides;
	j["rotationDegrees"] = s.rotationDegrees;
	return true;
}

bool deserializeRegularPolygon(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRegularPolygon s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.radius = j.value("radius", s.radius);
	s.sides = j.value("sides", s.sides);
	s.rotationDegrees = j.value("rotationDegrees", s.rotationDegrees);
	reg.emplace_or_replace<ecs::CRegularPolygon>(e, s);
	return true;
}

bool serializeStar(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CStar>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CStar>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["radius"] = s.radius;
	j["innerRadius"] = s.innerRadius;
	j["points"] = s.points;
	j["rotationDegrees"] = s.rotationDegrees;
	return true;
}

bool deserializeStar(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CStar s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.radius = j.value("radius", s.radius);
	s.innerRadius = j.value("innerRadius", s.innerRadius);
	s.points = j.value("points", s.points);
	s.rotationDegrees = j.value("rotationDegrees", s.rotationDegrees);
	reg.emplace_or_replace<ecs::CStar>(e, s);
	return true;
}

bool serializeArc(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CArc>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CArc>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["rx"] = s.rx;
	j["ry"] = s.ry;
	if (s.isCircular()) {
		j["radius"] = s.rx;
	}
	j["startAngleDegrees"] = s.startAngleDegrees;
	j["endAngleDegrees"] = s.endAngleDegrees;
	j["pie"] = s.pie;
	return true;
}

bool deserializeArc(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CArc s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	if (j.contains("rx") || j.contains("ry")) {
		s.rx = j.value("rx", j.value("radius", s.rx));
		s.ry = j.value("ry", j.value("radius", s.ry));
	} else {
		s.setRadius(j.value("radius", s.rx));
	}
	s.startAngleDegrees = j.value("startAngleDegrees", s.startAngleDegrees);
	s.endAngleDegrees = j.value("endAngleDegrees", s.endAngleDegrees);
	s.pie = j.value("pie", s.pie);
	reg.emplace_or_replace<ecs::CArc>(e, s);
	return true;
}

bool serializeSpline(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CSpline>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CSpline>(e);
	j["degree"] = s.degree;
	j["closed"] = s.closed;
	j["controlPoints"] = ordered_json::array();
	for (const auto& p : s.controlPoints) {
		j["controlPoints"].push_back({p.x, p.y});
	}
	j["knots"] = s.knots;
	if (!s.weights.empty()) {
		j["weights"] = s.weights;
	}
	if (!s.fitPoints.empty()) {
		j["fitPoints"] = ordered_json::array();
		for (const auto& p : s.fitPoints) {
			j["fitPoints"].push_back({p.x, p.y});
		}
	}
	return true;
}

bool deserializeSpline(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CSpline s;
	s.degree = j.value("degree", s.degree);
	s.closed = j.value("closed", s.closed);
	if (j.contains("controlPoints") && j["controlPoints"].is_array()) {
		for (const auto& p : j["controlPoints"]) {
			s.controlPoints.push_back(vec2FromJson(p));
		}
	}
	if (j.contains("knots") && j["knots"].is_array()) {
		for (const auto& k : j["knots"]) {
			s.knots.push_back(k.get<float>());
		}
	}
	if (j.contains("weights") && j["weights"].is_array()) {
		for (const auto& w : j["weights"]) {
			s.weights.push_back(w.get<float>());
		}
	}
	if (j.contains("fitPoints") && j["fitPoints"].is_array()) {
		for (const auto& p : j["fitPoints"]) {
			s.fitPoints.push_back(vec2FromJson(p));
		}
	}
	reg.emplace_or_replace<ecs::CSpline>(e, std::move(s));
	return true;
}

bool serializeSpline3d(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CSpline3d>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CSpline3d>(e);
	j["degree"] = s.degree;
	if (s.closed) {
		j["closed"] = true;
	}
	j["controlPoints"] = ordered_json::array();
	for (const auto& p : s.controlPoints) {
		j["controlPoints"].push_back(vec3ToJson(p));
	}
	j["knots"] = s.knots;
	if (!s.weights.empty()) {
		j["weights"] = s.weights;
	}
	if (!s.fitPoints.empty()) {
		j["fitPoints"] = ordered_json::array();
		for (const auto& p : s.fitPoints) {
			j["fitPoints"].push_back(vec3ToJson(p));
		}
	}
	return true;
}

bool deserializeSpline3d(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CSpline3d s;
	s.degree = j.value("degree", s.degree);
	s.closed = j.value("closed", s.closed);
	if (j.contains("controlPoints") && j["controlPoints"].is_array()) {
		for (const auto& p : j["controlPoints"]) {
			s.controlPoints.push_back(vec3FromJson(p));
		}
	}
	if (j.contains("knots") && j["knots"].is_array()) {
		for (const auto& k : j["knots"]) {
			s.knots.push_back(k.get<float>());
		}
	}
	if (j.contains("weights") && j["weights"].is_array()) {
		for (const auto& w : j["weights"]) {
			s.weights.push_back(w.get<float>());
		}
	}
	if (j.contains("fitPoints") && j["fitPoints"].is_array()) {
		for (const auto& p : j["fitPoints"]) {
			s.fitPoints.push_back(vec3FromJson(p));
		}
	}
	reg.emplace_or_replace<ecs::CSpline3d>(e, std::move(s));
	return true;
}

bool serializeNurbsSurface(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CNurbsSurface>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CNurbsSurface>(e);
	j["degreeU"] = s.degreeU;
	j["degreeV"] = s.degreeV;
	j["countU"] = s.countU;
	j["countV"] = s.countV;
	j["controlPoints"] = ordered_json::array();
	for (const auto& p : s.controlPoints) {
		j["controlPoints"].push_back(vec3ToJson(p));
	}
	j["knotsU"] = s.knotsU;
	j["knotsV"] = s.knotsV;
	if (!s.weights.empty()) {
		j["weights"] = s.weights;
	}
	if (s.closedU) {
		j["closedU"] = true;
	}
	if (s.closedV) {
		j["closedV"] = true;
	}
	return true;
}

bool deserializeNurbsSurface(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CNurbsSurface s;
	s.degreeU = j.value("degreeU", s.degreeU);
	s.degreeV = j.value("degreeV", s.degreeV);
	s.countU = j.value("countU", s.countU);
	s.countV = j.value("countV", s.countV);
	s.closedU = j.value("closedU", s.closedU);
	s.closedV = j.value("closedV", s.closedV);
	if (j.contains("controlPoints") && j["controlPoints"].is_array()) {
		for (const auto& p : j["controlPoints"]) {
			s.controlPoints.push_back(vec3FromJson(p));
		}
	}
	if (j.contains("knotsU") && j["knotsU"].is_array()) {
		for (const auto& k : j["knotsU"]) {
			s.knotsU.push_back(k.get<float>());
		}
	}
	if (j.contains("knotsV") && j["knotsV"].is_array()) {
		for (const auto& k : j["knotsV"]) {
			s.knotsV.push_back(k.get<float>());
		}
	}
	if (j.contains("weights") && j["weights"].is_array()) {
		for (const auto& w : j["weights"]) {
			s.weights.push_back(w.get<float>());
		}
	}
	reg.emplace_or_replace<ecs::CNurbsSurface>(e, std::move(s));
	return true;
}

bool serializeRing(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CRing>(e)) {
		return false;
	}
	const auto& s = reg.get<ecs::CRing>(e);
	j["cx"] = s.cx;
	j["cy"] = s.cy;
	j["outerRadius"] = s.outerRadius;
	j["innerRadius"] = s.innerRadius;
	return true;
}

bool deserializeRing(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CRing s;
	s.cx = j.value("cx", s.cx);
	s.cy = j.value("cy", s.cy);
	s.outerRadius = j.value("outerRadius", s.outerRadius);
	s.innerRadius = j.value("innerRadius", s.innerRadius);
	reg.emplace_or_replace<ecs::CRing>(e, s);
	return true;
}

const char* meshModeName(ecs::CMesh::Mode mode) {
	switch (mode) {
	case ecs::CMesh::Mode::Triangles:
		return "Triangles";
	case ecs::CMesh::Mode::Lines:
		return "Lines";
	case ecs::CMesh::Mode::LineStrip:
		return "LineStrip";
	}
	return "Triangles";
}

ecs::CMesh::Mode meshModeFromName(const std::string& name) {
	if (name == "Lines") {
		return ecs::CMesh::Mode::Lines;
	}
	if (name == "LineStrip") {
		return ecs::CMesh::Mode::LineStrip;
	}
	return ecs::CMesh::Mode::Triangles;
}

bool serializeMesh(entt::registry& reg, entt::entity e, ordered_json& j) {
	if (!reg.all_of<ecs::CMesh>(e)) {
		return false;
	}
	const auto& m = reg.get<ecs::CMesh>(e);
	j["mode"] = meshModeName(m.mode);
	ordered_json positions = ordered_json::array();
	for (const auto& p : m.positions) {
		positions.push_back(vec3ToJson(p));
	}
	j["positions"] = std::move(positions);
	j["indices"] = m.indices;
	if (!m.loops.empty()) {
		j["loops"] = m.loops;
		j["loopSizes"] = m.loopSizes;
	}
	if (!m.faceColors.empty()) {
		ordered_json colors = ordered_json::array();
		for (const auto& c : m.faceColors) {
			colors.push_back(vec4ToJson(c));
		}
		j["faceColors"] = std::move(colors);
	}
	if (!m.facePalette.empty()) {
		j["facePalette"] = m.facePalette;
	}
	if (!m.texcoords.empty()) {
		ordered_json uvs = ordered_json::array();
		for (const auto& t : m.texcoords) {
			uvs.push_back(vec2ToJson(t));
		}
		j["texcoords"] = std::move(uvs);
	}
	if (!m.normals.empty()) {
		ordered_json ns = ordered_json::array();
		for (const auto& n : m.normals) {
			ns.push_back(vec3ToJson(n));
		}
		j["normals"] = std::move(ns);
	}
	return true;
}

bool deserializeMesh(entt::registry& reg, entt::entity e, const ordered_json& j) {
	ecs::CMesh m;
	m.mode = meshModeFromName(j.value("mode", std::string("Triangles")));
	// Contract wire is tightly packed float[] (x0,y0,z0,...). Kit-written
	// round-trips may still carry nested [x,y,z] rows - accept both.
	if (j.contains("positions") && j["positions"].is_array() && !j["positions"].empty()) {
		const auto& positions = j["positions"];
		if (positions[0].is_number()) {
			for (size_t i = 0; i + 2 < positions.size(); i += 3) {
				m.positions.emplace_back(positions[i].get<float>(), positions[i + 1].get<float>(),
										 positions[i + 2].get<float>());
			}
		} else {
			for (const auto& p : positions) {
				m.positions.push_back(vec3FromJson(p));
			}
		}
	}
	if (j.contains("indices") && j["indices"].is_array()) {
		m.indices = j["indices"].get<std::vector<uint32_t>>();
	}
	if (j.contains("loops") && j["loops"].is_array()) {
		m.loops = j["loops"].get<std::vector<uint32_t>>();
	}
	if (j.contains("loopSizes") && j["loopSizes"].is_array()) {
		m.loopSizes = j["loopSizes"].get<std::vector<uint32_t>>();
	}
	if (j.contains("faceColors") && j["faceColors"].is_array()) {
		for (const auto& c : j["faceColors"]) {
			if (c.is_array() && c.size() >= 3) {
				m.faceColors.push_back(rgbaFromJson(c));
			}
		}
	}
	if (j.contains("facePalette") && j["facePalette"].is_array()) {
		m.facePalette = j["facePalette"].get<std::vector<uint8_t>>();
	}
	if (j.contains("texcoords") && j["texcoords"].is_array() && !j["texcoords"].empty()) {
		const auto& uvs = j["texcoords"];
		if (uvs[0].is_number()) {
			for (size_t i = 0; i + 1 < uvs.size(); i += 2) {
				m.texcoords.emplace_back(uvs[i].get<float>(), uvs[i + 1].get<float>());
			}
		} else {
			for (const auto& t : uvs) {
				m.texcoords.push_back(vec2FromJson(t));
			}
		}
	}
	if (j.contains("normals") && j["normals"].is_array() && !j["normals"].empty()) {
		const auto& ns = j["normals"];
		if (ns[0].is_number()) {
			for (size_t i = 0; i + 2 < ns.size(); i += 3) {
				m.normals.emplace_back(ns[i].get<float>(), ns[i + 1].get<float>(),
									   ns[i + 2].get<float>());
			}
		} else {
			for (const auto& n : ns) {
				m.normals.push_back(vec3FromJson(n));
			}
		}
		if (m.normals.size() != m.positions.size()) {
			m.normals.clear();
		}
	}
	if (!m.loopSizes.empty()) {
		ecs::meshTriangulate(m);
	} else {
		ecs::meshFinishFaces(m);
	}
	reg.emplace_or_replace<ecs::CMesh>(e, m);
	return true;
}

} // namespace

namespace project {
namespace serializers_detail {

void registerGeometrySerializers(ComponentSerializerRegistry& registry) {
	using project::addBoolMemberSerializer;
	using project::addMarkerSerializer;
	using project::addSerializer;
	using project::EntityIdMap;

	addSerializer<ecs::CTransform>(registry, "Transform", "rig.spatial.transform",
								   serializeTransform, deserializeTransform);
	addSerializer<ecs::CRectangle>(registry, "Rectangle", "rig.geometry.rectangle",
								   serializeRectangle, deserializeRectangle);
	addSerializer<ecs::CEllipse>(registry, "Ellipse", "rig.geometry.ellipse", serializeEllipse,
								 deserializeEllipse);
	addSerializer<ecs::CLine>(registry, "Line", "rig.geometry.line", serializeLine,
							  deserializeLine);
	addSerializer<ecs::CPolygon>(registry, "Polygon", "rig.geometry.polygon", serializePolygon,
								 deserializePolygon);
	addSerializer<ecs::CRegularPolygon>(registry, "RegularPolygon", "rig.geometry.regular_polygon",
										serializeRegularPolygon, deserializeRegularPolygon);
	addSerializer<ecs::CStar>(registry, "Star", "rig.geometry.star", serializeStar,
							  deserializeStar);
	addSerializer<ecs::CArc>(registry, "Arc", "rig.geometry.arc", serializeArc, deserializeArc);
	addSerializer<ecs::CSpline>(registry, "Spline", "rig.geometry.spline", serializeSpline,
								deserializeSpline);
	addSerializer<ecs::CSpline3d>(registry, "Spline3d", "rig.geometry.spline3d", serializeSpline3d,
								  deserializeSpline3d);
	addSerializer<ecs::CNurbsSurface>(registry, "NurbsSurface", "rig.geometry.nurbs_surface",
									  serializeNurbsSurface, deserializeNurbsSurface);
	addSerializer<ecs::CRing>(registry, "Ring", "rig.geometry.ring", serializeRing,
							  deserializeRing);
	addSerializer<ecs::CMesh>(registry, "Mesh", "rig.geometry.mesh", serializeMesh,
							  deserializeMesh);
}

} // namespace serializers_detail
} // namespace project
} // namespace rigkit
