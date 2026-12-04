#include "OrbitNav.h"

#include "CCamera.h"
#include "CMesh.h"
#include "COrbitDrive.h"
#include "CSelection.h"
#include "CTransform.h"
#include "SHierarchy.h"
#include "rig/create.h"

#include <glm/gtc/matrix_inverse.hpp>
#include <glm/gtc/quaternion.hpp>
#include <algorithm>
#include <cmath>

namespace rig {
namespace {

void clampOrbit(rigkit::ecs::COrbitDrive& orbit) {
	orbit.pitch = std::clamp(orbit.pitch, -kOrbitPitchLimit, kOrbitPitchLimit);
	if (orbit.radius < 1e-3f) {
		orbit.radius = 1e-3f;
	}
	orbit.height = std::sin(orbit.pitch) * orbit.radius;
}

bool cameraIsOrtho(rigkit::MEcs& ecs, entt::entity cam) {
	return ecs.hasComponent<rigkit::ecs::CCamera>(cam) &&
		   ecs.getComponent<rigkit::ecs::CCamera>(cam).projection ==
			   rigkit::ecs::CCamera::Projection::Orthographic;
}

// A framed bed is about this many millimetres per pixel. Tighter views take
// larger zoom notches.
constexpr float kOverviewMmPerPx = 0.25f;

float viewMmPerPixel(const rigkit::ecs::CCamera* cam, float distance, float viewH) {
	const float dist = std::max(distance, 1e-4f);
	if (!cam || viewH <= 1.f) {
		return dist * 0.0025f;
	}
	if (cam->projection == rigkit::ecs::CCamera::Projection::Orthographic) {
		return std::max(cam->orthoHeight, 1e-4f) / viewH;
	}
	const float halfFov = glm::radians(cam->fovYDegrees) * 0.5f;
	return (2.f * dist * std::tan(halfFov)) / viewH;
}

// Distance that sets zoom speed: the pivot under the cursor when we have
// one, otherwise the orbit standoff. Ortho uses orthoHeight.
float subjectDistance(rigkit::MEcs& ecs, entt::entity cam, const rigkit::ecs::COrbitDrive& orbit,
					  const OrbitNavFrame& frame, const rigkit::ecs::CCamera* camPod) {
	if (camPod && camPod->projection == rigkit::ecs::CCamera::Projection::Orthographic) {
		return std::max(camPod->orthoHeight, 1e-4f);
	}
	if (frame.havePivot && ecs.hasComponent<rigkit::ecs::CTransform>(cam)) {
		const float d =
			glm::length(ecs.getComponent<rigkit::ecs::CTransform>(cam).position - frame.pivot);
		if (d > 1e-4f) {
			return d;
		}
	}
	return std::max(orbit.radius, 1e-3f);
}

void syncOrbitClips(rigkit::MEcs& ecs, entt::entity cam, const rigkit::ecs::COrbitDrive& orbit) {
	if (!ecs.hasComponent<rigkit::ecs::CCamera>(cam)) {
		return;
	}
	auto& camPod = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	if (camPod.projection == rigkit::ecs::CCamera::Projection::Orthographic) {
		// Radius is the standoff; zoom lives on orthoHeight (Plotter CAD rule).
		camPod.nearClip = 0.1f;
		const float poseDist = orbit.radius;
		camPod.farClip =
			std::max(1000.f, poseDist + 4.f * std::max(camPod.orthoHeight, orbit.radius));
	} else {
		// Depth step at the pivot is about radius / (nearRatio * 2^bits).
		// Five percent of the standoff keeps that step under the gap between
		// overlapping beads, so a zoom does not let the underside show
		// through. The rest stays in front of the near plane, so a dolly
		// does not clip a bump until the eye is inside the part. Far stays
		// wide enough for a printer-sized bed.
		camPod.nearClip = std::max(1e-3f, orbit.radius * 0.05f);
		camPod.farClip = std::max(2000.f, orbit.radius * 12.f);
	}
}

bool meshWorldBounds(rigkit::MEcs& ecs, entt::entity e, glm::vec3& bmin, glm::vec3& bmax) {
	if (!ecs.hasComponent<rigkit::ecs::CMesh>(e) || !ecs.hasComponent<rigkit::ecs::CTransform>(e)) {
		return false;
	}
	const auto& mesh = ecs.getComponent<rigkit::ecs::CMesh>(e);
	if (mesh.mode != rigkit::ecs::CMesh::Mode::Triangles || mesh.positions.empty()) {
		return false;
	}
	const glm::mat4& world = ecs.getComponent<rigkit::ecs::CTransform>(e).world;
	for (const auto& p : mesh.positions) {
		const glm::vec3 w = glm::vec3(world * glm::vec4(p, 1.f));
		bmin = glm::min(bmin, w);
		bmax = glm::max(bmax, w);
	}
	return true;
}

} // namespace

glm::vec3 orbitEye(const rigkit::ecs::COrbitDrive& orbit) {
	const float cp = std::cos(orbit.pitch);
	const float sp = std::sin(orbit.pitch);
	const float sy = std::sin(orbit.yaw);
	const float cy = std::cos(orbit.yaw);
	const float r = orbit.radius;
	if (orbit.worldUp == rigkit::ecs::COrbitDrive::WorldUp::Z) {
		// Host Space: yaw about +Z, pitch 0 in the XY plane, yaw 0 from -Y (Front).
		return orbit.target + glm::vec3{sy * cp * r, -cy * cp * r, sp * r};
	}
	return orbit.target + glm::vec3{sy * cp * r, sp * r, cy * cp * r};
}

void orbitViewAxes(const rigkit::ecs::COrbitDrive& orbit, glm::vec3& outRight, glm::vec3& outUp) {
	const float cp = std::cos(orbit.pitch);
	const float sp = std::sin(orbit.pitch);
	const float sy = std::sin(orbit.yaw);
	const float cy = std::cos(orbit.yaw);
	if (orbit.worldUp == rigkit::ecs::COrbitDrive::WorldUp::Z) {
		outRight = glm::vec3{cy, sy, 0.f};
		outUp = glm::vec3{-sy * sp, cy * sp, cp};
		return;
	}
	outRight = glm::vec3{cy, 0.f, -sy};
	outUp = glm::vec3{-sy * sp, cp, -cy * sp};
}

void orbitApply(rigkit::MEcs& ecs, entt::entity cam) {
	if (cam == entt::null || !ecs.hasComponent<rigkit::ecs::COrbitDrive>(cam) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(cam)) {
		return;
	}
	auto& orbit = ecs.getComponent<rigkit::ecs::COrbitDrive>(cam);
	clampOrbit(orbit);
	const glm::vec3 eye = orbitEye(orbit);
	glm::vec3 up = orbit.worldUpVec();
	const glm::vec3 toTarget = orbit.target - eye;
	const float len = glm::length(toTarget);
	if (len > 1e-6f && std::abs(glm::dot(toTarget / len, up)) > 0.995f) {
		// Looking along worldUp (Top / Bottom) - worldUp is collinear with the
		// look axis, so lookAt would discard yaw. Use the spherical screen-up
		// so a Top tumble still spins the sheet.
		glm::vec3 unusedRight{};
		orbitViewAxes(orbit, unusedRight, up);
	}
	lookAt(ecs.getComponent<rigkit::ecs::CTransform>(cam), eye, orbit.target, up);
	syncOrbitClips(ecs, cam, orbit);
}

void orbitNavigate(rigkit::MEcs& ecs, entt::entity cam, const OrbitNavFrame& frame,
				   OrbitNavState& state) {
	if (cam == entt::null || !ecs.hasComponent<rigkit::ecs::COrbitDrive>(cam) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(cam)) {
		state.dragging = false;
		return;
	}
	auto& orbit = ecs.getComponent<rigkit::ecs::COrbitDrive>(cam);
	// Wheel is not a drag - apply even when gizmo/UI blocked the buttons.
	if (std::fabs(frame.wheel) > 1e-4f) {
		orbit.enabled = false;
		const rigkit::ecs::CCamera* camPod = nullptr;
		if (ecs.hasComponent<rigkit::ecs::CCamera>(cam)) {
			camPod = &ecs.getComponent<rigkit::ecs::CCamera>(cam);
		}
		const float dist = subjectDistance(ecs, cam, orbit, frame, camPod);
		const float mmPerPx = viewMmPerPixel(camPod, dist, frame.viewH);
		// 10% at overview. Closer views compound extra notches so the picture
		// still changes when the subject already fills the frame. Cap a flick.
		const float gain = std::clamp(kOverviewMmPerPx / std::max(mmPerPx, 1e-5f), 1.f, 4.f);
		const float steps = std::clamp(frame.wheel * gain, -12.f, 12.f);
		const float factor = std::pow(0.9f, steps);
		if (frame.havePivot) {
			// Zoom anchored under the cursor: scale the rig about the pivot so
			// the picked point keeps its screen position.
			orbit.target = frame.pivot + (orbit.target - frame.pivot) * factor;
		}
		if (cameraIsOrtho(ecs, cam)) {
			auto& orthoCam = ecs.getComponent<rigkit::ecs::CCamera>(cam);
			orthoCam.orthoHeight = std::max(1e-4f, orthoCam.orthoHeight * factor);
		} else {
			orbit.radius *= factor;
		}
		orbitApply(ecs, cam);
	}
	if (frame.blocked) {
		state.dragging = false;
		return;
	}

	const bool drag = frame.orbit || frame.pan || frame.dolly;
	if (drag) {
		if (!state.dragging) {
			state.dragging = true;
			state.lastX = frame.mouseX;
			state.lastY = frame.mouseY;
			state.pivot = frame.pivot;
			state.havePivot = frame.havePivot;
			orbit.enabled = false;
		} else {
			const float dx = frame.mouseX - state.lastX;
			const float dy = frame.mouseY - state.lastY;
			state.lastX = frame.mouseX;
			state.lastY = frame.mouseY;
			if (frame.dolly) {
				const float factor = dy > 0.f ? 1.01f : 0.99f;
				if (cameraIsOrtho(ecs, cam)) {
					auto& camPod = ecs.getComponent<rigkit::ecs::CCamera>(cam);
					camPod.orthoHeight = std::max(1e-4f, camPod.orthoHeight * factor);
				} else {
					orbit.radius *= factor;
				}
			} else if (frame.pan) {
				glm::vec3 right{};
				glm::vec3 up{};
				orbitViewAxes(orbit, right, up);
				const rigkit::ecs::CCamera* camPod =
					ecs.hasComponent<rigkit::ecs::CCamera>(cam)
						? &ecs.getComponent<rigkit::ecs::CCamera>(cam)
						: nullptr;
				// Truck at the further of the orbit standoff and the press
				// pivot. Zoom-to-cursor can leave radius smaller than the
				// wall under the pointer; scaling only by radius then makes
				// the visible surface crawl. A nearer pivot stays at radius
				// so a close hit does not freeze the truck.
				float dist = orbit.radius;
				if (state.havePivot && ecs.hasComponent<rigkit::ecs::CTransform>(cam)) {
					const float pivotDist = glm::length(
						ecs.getComponent<rigkit::ecs::CTransform>(cam).position - state.pivot);
					if (pivotDist > 1e-4f) {
						dist = std::max(dist, pivotDist);
					}
				}
				const float worldPerPixel = viewMmPerPixel(camPod, dist, frame.viewH);
				orbit.target +=
					orbitTruckDelta(frame.presentOrigin, right, up, dx, dy, worldPerPixel);
			} else {
				// Drag right swings the eye right (yaw -dx). Drag down raises the
				// eye (pitch +dy): horizontal orbit turns the front, vertical
				// orbit raises toward the top. Soften ortho when zoomed in so
				// a tight frame does not fling.
				float tumble = 0.005f;
				if (cameraIsOrtho(ecs, cam) && frame.viewH > 1.f &&
					ecs.hasComponent<rigkit::ecs::CCamera>(cam)) {
					const float mmPerPx =
						ecs.getComponent<rigkit::ecs::CCamera>(cam).orthoHeight / frame.viewH;
					tumble *= std::clamp(mmPerPx / 0.5f, 0.12f, 1.f);
				}
				const float dYaw = -dx * tumble;
				const float newPitch =
					std::clamp(orbit.pitch + dy * tumble, -kOrbitPitchLimit, kOrbitPitchLimit);
				if (state.havePivot) {
					glm::vec3 right{};
					glm::vec3 unusedUp{};
					orbitViewAxes(orbit, right, unusedUp);
					const glm::quat rot = glm::angleAxis(dYaw, orbit.worldUpVec()) *
										  glm::angleAxis(orbit.pitch - newPitch, right);
					orbit.target = state.pivot + rot * (orbit.target - state.pivot);
				}
				orbit.yaw += dYaw;
				orbit.pitch = newPitch;
			}
			orbitApply(ecs, cam);
		}
	} else {
		state.dragging = false;
	}
}

glm::vec3 orbitPickPivot(rigkit::MEcs& ecs, entt::entity cam, float ndcX, float ndcY,
						 float aspect) {
	glm::vec3 target{0.f};
	float radius = 0.f;
	glm::vec3 up{0.f, 1.f, 0.f};
	if (cam != entt::null && ecs.hasComponent<rigkit::ecs::COrbitDrive>(cam)) {
		const auto& orbit = ecs.getComponent<rigkit::ecs::COrbitDrive>(cam);
		target = orbit.target;
		radius = orbit.radius;
		up = orbit.worldUpVec();
	}
	if (cam == entt::null || !ecs.hasComponent<rigkit::ecs::CCamera>(cam) ||
		!ecs.hasComponent<rigkit::ecs::CTransform>(cam)) {
		return target;
	}
	const auto& camPod = ecs.getComponent<rigkit::ecs::CCamera>(cam);
	const glm::mat4 camToWorld = ecs.getComponent<rigkit::ecs::CTransform>(cam).localMatrix();
	const glm::mat4 inv = glm::inverse(camPod.projectionMatrix(aspect) * glm::inverse(camToWorld));
	glm::vec4 a = inv * glm::vec4(ndcX, ndcY, -1.f, 1.f);
	glm::vec4 b = inv * glm::vec4(ndcX, ndcY, 1.f, 1.f);
	if (std::abs(a.w) < 1e-8f || std::abs(b.w) < 1e-8f) {
		return target;
	}
	a /= a.w;
	b /= b.w;
	const glm::vec3 origin{a};
	const glm::vec3 dir = glm::normalize(glm::vec3(b - a));

	// Ground plane through target, normal = worldUp (Y=0 CAD / Z=0 Host Space).
	const float denomUp = glm::dot(dir, up);
	if (std::abs(denomUp) > 1e-4f) {
		const float t = glm::dot(target - origin, up) / denomUp;
		if (t > 0.f && (radius <= 0.f || t < 16.f * radius)) {
			return origin + dir * t;
		}
	}
	const glm::vec3 fwd = -glm::normalize(glm::vec3(camToWorld[2]));
	const float denom = std::max(glm::dot(dir, fwd), 1e-4f);
	return origin + dir * (glm::dot(target - origin, fwd) / denom);
}

bool orbitFrame(rigkit::MEcs& ecs, entt::entity cam, const glm::vec3& bmin, const glm::vec3& bmax) {
	if (cam == entt::null || !ecs.hasComponent<rigkit::ecs::COrbitDrive>(cam)) {
		return false;
	}
	const glm::vec3 extent = bmax - bmin;
	if (extent.x < 0.f || extent.y < 0.f || extent.z < 0.f) {
		return false;
	}
	auto& orbit = ecs.getComponent<rigkit::ecs::COrbitDrive>(cam);
	orbit.target = (bmin + bmax) * 0.5f;
	orbit.radius = std::max(glm::length(extent) * 1.1f, 2.5f);
	orbit.enabled = false;
	orbitApply(ecs, cam);
	return true;
}

bool orbitFrameMeshes(rigkit::MEcs& ecs, entt::entity cam) {
	rigkit::ecs::SHierarchy(ecs);
	glm::vec3 bmin(1e9f);
	glm::vec3 bmax(-1e9f);
	bool any = false;

	for (auto e : ecs.view<rigkit::ecs::CSelection>()) {
		const auto& sel = ecs.getComponent<rigkit::ecs::CSelection>(e);
		if (!sel.isSelected && !sel.isMultiSelected) {
			continue;
		}
		if (meshWorldBounds(ecs, e, bmin, bmax)) {
			any = true;
		}
	}
	if (!any) {
		bmin = glm::vec3(1e9f);
		bmax = glm::vec3(-1e9f);
		for (auto e : ecs.view<rigkit::ecs::CMesh, rigkit::ecs::CTransform>()) {
			if (meshWorldBounds(ecs, e, bmin, bmax)) {
				any = true;
			}
		}
	}
	return any && orbitFrame(ecs, cam, bmin, bmax);
}

void orbitFromView(rigkit::ecs::COrbitDrive& orbit, const glm::mat4& view,
				   rigkit::ecs::CTransform& camXf) {
	const glm::vec3 eye = glm::vec3(glm::inverse(view)[3]);
	const glm::vec3 off = eye - orbit.target;
	const float r = glm::length(off);
	if (r < 1e-3f) {
		return;
	}
	orbit.radius = r;
	if (orbit.worldUp == rigkit::ecs::COrbitDrive::WorldUp::Z) {
		orbit.yaw = std::atan2(off.x, -off.y);
		orbit.pitch = std::asin(std::clamp(off.z / r, -1.f, 1.f));
	} else {
		orbit.yaw = std::atan2(off.x, off.z);
		orbit.pitch = std::asin(std::clamp(off.y / r, -1.f, 1.f));
	}
	orbit.enabled = false;
	clampOrbit(orbit);
	lookAt(camXf, eye, orbit.target, orbit.worldUpVec());
}

} // namespace rig
