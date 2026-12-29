
/* -*-LIC_BEGIN-*- */
/*
*
* MaGE rendering framework
* Emmanuel Chaumont Copyright (c) 2013-2026
*
* This file is part of MaGE.
*
*    MaGE is free software: you can redistribute it and/or modify
*    it under the terms of the GNU General Public License as published by
*    the Free Software Foundation, either version 3 of the License, or
*    (at your option) any later version.
*
*    MaGE is distributed in the hope that it will be useful,
*    but WITHOUT ANY WARRANTY; without even the implied warranty of
*    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*    GNU General Public License for more details.
*
*    You should have received a copy of the GNU General Public License
*    along with MaGE.  If not, see <http://www.gnu.org/licenses/>.
*
*/
/* -*-LIC_END-*- */

#include "module_impl.h"
#include <string>

#include "aspects.h"
#include "datacloud.h"
#include "sysengine.h"

#include "streamersystem.h"

#include "maths_helpers.h"

using namespace mage;
using namespace mage::core;
using namespace mage::rendering;

void ModuleImpl::run(void)
{
	StreamedOpenEnv::run();

	auto dataCloud{ mage::rendering::Datacloud::getInstance() };

	auto streamerSystemInstance{ dynamic_cast<mage::StreamerSystem*>(SystemEngine::getInstance()->getSystem(streamerSystemSlot)) };
	
	/////////////////////////////////////////////////////

	{
		const auto raptorEntity{ streamerSystemInstance->getSceneEntityById("raptor_Entity")};
		if( raptorEntity )
		{
			const auto& animations_aspect{ raptorEntity->aspectAccess(core::animationsAspect::id) };

			const auto currentAnimationId{ animations_aspect.getComponent<std::string>("eg.std.currentAnimationId")->getPurpose() };

			const auto currentAnimationTicksDuration{ animations_aspect.getComponent<double>("eg.std.currentAnimationTicksDuration")->getPurpose() };
			const auto currentAnimationSecondsDuration{ animations_aspect.getComponent<double>("eg.std.currentAnimationSecondsDuration")->getPurpose() };
			const auto currentAnimationTicksProgress{ animations_aspect.getComponent<double>("eg.std.currentAnimationTicksProgress")->getPurpose() };
			const auto currentAnimationSecondsProgress{ animations_aspect.getComponent<double>("eg.std.currentAnimationSecondsProgress")->getPurpose() };


			dataCloud->updateDataValue<std::string>("app.current_animation.id", currentAnimationId);

			dataCloud->updateDataValue<double>("app.current_animation.ticks_duration", currentAnimationTicksDuration);
			dataCloud->updateDataValue<double>("app.current_animation.ticks_progress", currentAnimationTicksProgress);

			dataCloud->updateDataValue<double>("app.current_animation.seconds_duration", currentAnimationSecondsDuration);
			dataCloud->updateDataValue<double>("app.current_animation.seconds_progress", currentAnimationSecondsProgress);
		}
	}


	{
		// compute directional light cartesian coords

		mage::core::maths::Real4Vector light_spherical { m_light_ray, m_light_theta, m_light_phi, 1.0 };
		mage::core::maths::Real4Vector light_cartesian;
		mage::core::maths::sphericaltoCartesian(light_spherical, light_cartesian);
		dataCloud->updateDataValue<maths::Real4Vector>("mage.scene.light0.dir", light_cartesian);

		streamerSystemInstance->updateLightDirection(mage::core::maths::Real3Vector(light_cartesian[0], light_cartesian[1], light_cartesian[2]));
	}


	{
		const auto sphere2Entity{ m_entitygraph.node("sphere2_Entity").data() };
		const auto& world_aspect{ sphere2Entity->aspectAccess(core::worldAspect::id) };

		const std::pair<mage::rendering::Queue*, double> distance_to_cam_pair{ world_aspect.getComponent<std::pair<mage::rendering::Queue*, double>>("distance_to_camera")->getPurpose() };

		const double distance{ distance_to_cam_pair.second };

		const auto collimator_distance_text_node{ m_entitygraph.node("collimator_distance_text") };
		const auto collimator_distance_text_entity{ collimator_distance_text_node.data() };
		const auto& rendering_aspect{ collimator_distance_text_entity->aspectAccess(core::renderingAspect::id) };

		auto& queue_text{ rendering_aspect.getComponent<mage::rendering::Queue::Text>("queue_text")->getPurpose() };

		queue_text.text = std::to_string(distance);
	}

}