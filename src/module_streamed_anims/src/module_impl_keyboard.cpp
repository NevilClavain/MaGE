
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

#include "logger_service.h"
#include "logging.h"
#include "renderingqueuesystem.h"
#include "streamersystem.h"
#include "d3d11system.h"
#include "sysengine.h"
#include "datacloud.h"
#include "aspects.h"
#include "syncvariable.h"
#include "entitygraph_helpers.h"
#include "timecontrol.h"

using namespace mage;
using namespace mage::core;

void ModuleImpl::onKeyPress(long p_key)
{
	if (!m_appReady) return;

	auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(renderingQueueSystemSlot)) };
	auto& [mainView, secondaryView] { renderingQueueSystemInstance->getViewGroupCurrentViews("openenv_main_graph") };


	if ('Q' == p_key)
	{
		if ("camera_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("cameraGblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 60.0;
		}
		else if ("camera2_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("camera2_GblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 60.0;
		}
		else if ("camera3_Entity" == mainView)
		{
			auto& sliderJointEntityNode{ m_entitygraph.node("camera3_SliderJoint_Entity") };
			const auto sliderJointEntity{ sliderJointEntityNode.data() };
			auto& time_aspect{ sliderJointEntity->aspectAccess(core::timeAspect::id) };

			auto& z_slide_pos{ time_aspect.getComponent< SyncVariable>("z_slide_pos")->getPurpose() };

			z_slide_pos.direction = SyncVariable::Direction::DEC;
			z_slide_pos.state = SyncVariable::State::ON;
		}

	}
	else if ('W' == p_key)
	{
		if ("camera_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("cameraGblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = -60.0;
		}
		else if ("camera2_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("camera2_GblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = -60.0;
		}
		else if ("camera3_Entity" == mainView)
		{
			auto& sliderJointEntityNode{ m_entitygraph.node("camera3_SliderJoint_Entity") };
			const auto sliderJointEntity{ sliderJointEntityNode.data() };
			auto& time_aspect{ sliderJointEntity->aspectAccess(core::timeAspect::id) };

			auto& z_slide_pos{ time_aspect.getComponent< SyncVariable>("z_slide_pos")->getPurpose() };

			z_slide_pos.direction = SyncVariable::Direction::INC;
			z_slide_pos.state = SyncVariable::State::ON;

		}
	}
	else if (VK_CONTROL == p_key)
	{
		m_left_ctrl = true;
	}
}

void ModuleImpl::onEndKeyPress(long p_key)
{
	if (!m_appReady) return;

	auto& eventsLogger{ services::LoggerSharing::getInstance()->getLogger("Events") };

	auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(SystemEngine::getInstance()->getSystem(renderingQueueSystemSlot)) };
	auto& [mainView, secondaryView] { renderingQueueSystemInstance->getViewGroupCurrentViews("openenv_main_graph") };


	if (VK_ESCAPE == p_key)
	{
		_MAGE_DEBUG(eventsLogger, "EMIT EVENT -> CLOSE_APP");
		for (const auto& call : m_callbacks)
		{
			call(mage::interfaces::ModuleEvents::CLOSE_APP, 0);
		}
	}
	else if (VK_F1 == p_key)
	{
		if (m_show_mouse_cursor)
		{
			m_show_mouse_cursor = false;
		}
		else
		{
			m_show_mouse_cursor = true;
		}

		_MAGE_DEBUG(eventsLogger, "EMIT EVENT -> MOUSE_DISPLAY_CHANGED");
		for (const auto& call : m_callbacks)
		{
			call(mage::interfaces::ModuleEvents::MOUSE_DISPLAY_CHANGED, (int)m_show_mouse_cursor);
		}
	}
	else if (VK_F2 == p_key)
	{
		if (m_mouse_relative_mode)
		{
			m_mouse_relative_mode = false;
		}
		else
		{
			m_mouse_relative_mode = true;
		}

		_MAGE_DEBUG(eventsLogger, "EMIT EVENT -> MOUSE_MODE_CHANGED");
		for (const auto& call : m_callbacks)
		{
			call(mage::interfaces::ModuleEvents::MOUSE_MODE_CHANGED, (int)m_mouse_relative_mode);
		}
	}

	else if (VK_F4 == p_key)
	{
		if ("camera_Entity" == mainView)
		{
			renderingQueueSystemInstance->setViewGroupMainView("openenv_main_graph", "camera2_Entity");
		}
		else if ("camera2_Entity" == mainView)
		{
			renderingQueueSystemInstance->setViewGroupMainView("openenv_main_graph", "camera3_Entity");
		}
		else if ("camera3_Entity" == mainView)
		{
			renderingQueueSystemInstance->setViewGroupMainView("openenv_main_graph", "camera_Entity");
		}
	}
	else if (VK_F7 == p_key)
	{
		auto tc{ TimeControl::getInstance() };

		auto mode{ tc->getTimeFactor() };
		if (TimeControl::TimeScale::FREEZE == mode)
		{
			tc->setTimeFactor(TimeControl::TimeScale::NORMAL_TIME);
		}
		else if (TimeControl::TimeScale::NORMAL_TIME == mode)
		{
			tc->setTimeFactor(TimeControl::TimeScale::FREEZE);
		}
	}

	else if (VK_F8 == p_key)
	{
		//auto streamerSystem{ SystemEngine::getInstance()->getSystem(streamerSystemSlot) };
		//auto streamerSystemInstance{ dynamic_cast<mage::StreamerSystem*>(streamerSystem) };

		//...

		auto d3d11System{ SystemEngine::getInstance()->getSystem(d3d11SystemSlot) };
		auto d3d11SystemInstance{ dynamic_cast<mage::D3D11System*>(d3d11System) };

		//d3d11SystemInstance->dumpRenderingBuffer("CONTENT_FROM_RENDERINGQUEUE_DiffuseChannelScene_Entity", "CONTENT_FROM_RENDERINGQUEUE_DiffuseChannelScene_Entity.jpg");
		//d3d11SystemInstance->dumpRenderingBuffer("CONTENT_FROM_RENDERINGQUEUE_combiner_cumul_3_RGB__0_queue", "CONTENT_FROM_RENDERINGQUEUE_combiner_cumul_3_RGB__0_queue.jpg");
		//d3d11SystemInstance->dumpRenderingBuffer("CONTENT_FROM_RENDERINGQUEUE_DirectionalLitChannelScene_Entity", "CONTENT_FROM_RENDERINGQUEUE_DirectionalLitChannelScene_Entity.jpg");

		d3d11SystemInstance->dumpRenderingBuffer("CONTENT_FROM_RENDERINGQUEUE_ShadowMapChannelScene_Entity", "CONTENT_FROM_RENDERINGQUEUE_ShadowMapChannelScene_Entity.jpg");
		d3d11SystemInstance->dumpRenderingBuffer("CONTENT_FROM_RENDERINGQUEUE_ShadowsChannelScene_Entity", "CONTENT_FROM_RENDERINGQUEUE_ShadowsChannelScene_Entity.jpg");

		::MessageBox(0, "Render target dump done", "Mage", MB_OK | MB_ICONINFORMATION);
	}

	else if (VK_F9 == p_key)
	{
		//helpers::logEntitygraph(m_entitygraph);
		helpers::logEntitygraph(m_entitygraph, mage::helpers::EntitygraphDumpMode::ENTITYGRAPH_DUMP_MODE_ENTITY_ID_AND_QUEUES);
		
		auto renderingQueueSystem{ SystemEngine::getInstance()->getSystem(renderingQueueSystemSlot) };
		auto renderingQueueSystemInstance{ dynamic_cast<mage::RenderingQueueSystem*>(renderingQueueSystem) };

		renderingQueueSystemInstance->requestRenderingqueueLogging("screenRendering_Filter_DirectForward_Queue_Entity");
		//renderingQueueSystemInstance->requestRenderingqueueLogging("DiffuseChannelScene_Entity");
		//renderingQueueSystemInstance->requestRenderingqueueLogging("AmbientLitChannelScene_Entity");
		//renderingQueueSystemInstance->requestRenderingqueueLogging("EmissiveLitChannelScene_Entity");
		//renderingQueueSystemInstance->requestRenderingqueueLogging("ShadowsChannelScene_Entity");
		
		
		/*
		auto streamerSystem{ SystemEngine::getInstance()->getSystem(streamerSystemSlot) };
		auto streamerSystemInstance{ dynamic_cast<mage::StreamerSystem*>(streamerSystem) };

		streamerSystemInstance->dumpXTreeEntities();
		streamerSystemInstance->dumpXTree();
		*/

		::MessageBox(0, "Log dump done", "Mage", MB_OK | MB_ICONINFORMATION);
	}

	else if ('Q' == p_key)
	{
		if ("camera_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("cameraGblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 0.0;
		}
		else if ("camera2_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("camera2_GblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 0.0;
		}
		else if ("camera3_Entity" == mainView)
		{
			auto& sliderJointEntityNode{ m_entitygraph.node("camera3_SliderJoint_Entity") };
			const auto sliderJointEntity{ sliderJointEntityNode.data() };
			auto& time_aspect{ sliderJointEntity->aspectAccess(core::timeAspect::id) };

			auto& z_slide_pos{ time_aspect.getComponent< SyncVariable>("z_slide_pos")->getPurpose() };

			z_slide_pos.state = SyncVariable::State::OFF;
		}
	}

	else if ('W' == p_key)
	{
		if ("camera_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("cameraGblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 0.0;
		}
		else if ("camera2_Entity" == mainView)
		{
			auto& gblJointEntityNode{ m_entitygraph.node("camera2_GblJoint_Entity") };
			const auto gblJointEntity{ gblJointEntityNode.data() };

			auto& world_aspect{ gblJointEntity->aspectAccess(core::worldAspect::id) };

			double& speed{ world_aspect.getComponent<double>("gbl_speed")->getPurpose() };

			speed = 0.0;
		}
		else if ("camera3_Entity" == mainView)
		{
			auto& sliderJointEntityNode{ m_entitygraph.node("camera3_SliderJoint_Entity") };
			const auto sliderJointEntity{ sliderJointEntityNode.data() };
			auto& time_aspect{ sliderJointEntity->aspectAccess(core::timeAspect::id) };

			auto& z_slide_pos{ time_aspect.getComponent< SyncVariable>("z_slide_pos")->getPurpose() };

			z_slide_pos.state = SyncVariable::State::OFF;
		}
	}

	else if (VK_SPACE == p_key)
	{
		auto streamerSystemInstance{ dynamic_cast<mage::StreamerSystem*>(SystemEngine::getInstance()->getSystem(streamerSystemSlot)) };

		static bool draw_it{ true };

		if(draw_it)
		{ 
			streamerSystemInstance->requestEntityRendering("wall_Entity", false);
			draw_it = false;
		}
		else
		{
			streamerSystemInstance->requestEntityRendering("wall_Entity", true);
			draw_it = true;
		}
		
	}

	else if (VK_CONTROL == p_key)
	{
		m_left_ctrl = false;
	}
}

void ModuleImpl::onKeyPulse(long p_key)
{
}

void ModuleImpl::onChar(long p_char, long p_scan)
{
}