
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

#include "renderingpasses_helpers.h"
#include "entitygraph_helpers.h"

#include "entitygraph.h"
#include "entity.h"
#include "aspects.h"

#include "trianglemeshe.h"
#include "linemeshe.h"

using namespace mage::core;
using namespace mage::helpers;


void RenderingChannels::createDefaultChannelConfig(const std::string& p_queue_entity_id, const std::string& p_rendering_channel_type)
{
	ChannelConfig cc;
	cc.queue_entity_id = p_queue_entity_id;
	cc.rendering_channel_type = p_rendering_channel_type;

	m_configs_table.emplace(p_queue_entity_id, cc);
}

ChannelConfig RenderingChannels::getChannelConfig(const std::string& p_queue_entity_id) const
{
	return m_configs_table.at(p_queue_entity_id);
}

std::unordered_map<std::string, Entity*> RenderingChannels::registerToQueues(mage::core::Entitygraph& p_entitygraph,
									mage::core::Entity* p_entity,					
									const ChannelsRendering& p_channelsRendering)
{
	std::unordered_map<std::string, core::Entity*> proxy_entities;

	const std::string base_entity_id{ p_entity->getId() };

	for (const auto& e : p_channelsRendering.configs)
	{
		std::string proxy_entity_name = base_entity_id + std::string("_") + e.first + std::string("_ProxyEntity");

		const auto proxy_entity{ helpers::plugRenderingProxyEntity(p_entitygraph, 
																e.second.queue_entity_id, 
																proxy_entity_name,
																e.second.vshader,
																e.second.pshader,
																e.second.rs_list,
																e.second.rendering_order,
																e.second.textures_files_list) };

		///// plug textures references if any
		auto& proxy_entity_resource_aspect{ proxy_entity->aspectAccess(core::resourcesAspect::id) };

		int counter{ 0 };
		for (const auto& t : e.second.textures_ptr_list)
		{
			std::string comp_id{ "texture_ref" + std::to_string(counter++) };
			proxy_entity_resource_aspect.addComponent<std::pair<size_t, Texture>*>(comp_id, t);
		}

		
		///// link triangle meshe to related entity in scenegraph side 
		const auto& base_entity_resource_aspect{ p_entity->aspectAccess(core::resourcesAspect::id) };

		
		//auto* meshe_ref{ &base_entity_resource_aspect.getComponent<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>("meshe")->getPurpose() };
		//proxy_entity_resource_aspect.addComponent<std::pair<std::pair<std::string, std::string>, TriangleMeshe>*>("meshe_ref", meshe_ref);
		
		const auto triangles_meshe_refs_list { base_entity_resource_aspect.getComponentsByType<std::pair<std::pair<std::string, std::string>, TriangleMeshe>>() };
		if (triangles_meshe_refs_list.size())
		{
			std::pair<std::pair<std::string, std::string>, TriangleMeshe>* meshe_ref{ &triangles_meshe_refs_list.at(0)->getPurpose()};
			proxy_entity_resource_aspect.addComponent<std::pair<std::pair<std::string, std::string>, TriangleMeshe>*>("meshe_ref", meshe_ref);
		}
		
		const auto lines_meshe_refs_list{ base_entity_resource_aspect.getComponentsByType<std::pair<std::pair<std::string, std::string>, LineMeshe>>() };
		if (lines_meshe_refs_list.size())
		{
			std::pair<std::pair<std::string, std::string>, LineMeshe>* meshe_ref{ &lines_meshe_refs_list.at(0)->getPurpose() };
			proxy_entity_resource_aspect.addComponent<std::pair<std::pair<std::string, std::string>, LineMeshe>*>("meshe_ref", meshe_ref);
		}
		

		auto& proxy_entity_world_aspect{ proxy_entity->makeAspect(core::worldAspect::id) };
		
		proxy_entity_world_aspect.addComponent<Entity*>("scene_entity", p_entity);

		// if animation aspect in entity, connect vshader

		if (p_entity->hasAspect(core::animationsAspect::id))
		{
			std::pair<std::string, Shader>* vshader_ref{ &proxy_entity_resource_aspect.getComponent<std::pair<std::string, Shader>>("vertexShader")->getPurpose() };

			auto& entity_animations_aspect{ p_entity->aspectAccess(core::animationsAspect::id) };
			entity_animations_aspect.getComponent<std::vector<std::pair<std::string, Shader>*>>("target_vshaders")->getPurpose().push_back(vshader_ref);
		}

		proxy_entities[e.first] = proxy_entity;
	}

	///// manage shader args

	for (const auto& e : p_channelsRendering.vertex_shaders_params)
	{
		const std::string channel_id{ e.first };

		if (proxy_entities.count(channel_id))
		{
			const auto& rendering_aspect{ proxy_entities.at(channel_id)->aspectAccess(core::renderingAspect::id)};
			rendering::DrawingControl& drawingControl{ rendering_aspect.getComponent<mage::rendering::DrawingControl>("drawingControl")->getPurpose() };

			const auto& args_cnx{ e.second };
			for (const auto& c : args_cnx)
			{
				drawingControl.vshaders_map.push_back(std::make_pair(c.first, c.second));
			}
		}
		else
		{
			_EXCEPTION("Cannot find " + channel_id + " passes config table");
		}
	}

	for (const auto& e : p_channelsRendering.pixel_shaders_params)
	{
		const std::string channel_id{ e.first };

		if (proxy_entities.count(channel_id))
		{
			const auto& rendering_aspect{ proxy_entities.at(channel_id)->aspectAccess(core::renderingAspect::id) };
			rendering::DrawingControl& drawingControl{ rendering_aspect.getComponent<mage::rendering::DrawingControl>("drawingControl")->getPurpose() };

			const auto& args_cnx{ e.second };
			for (const auto& c : args_cnx)
			{
				drawingControl.pshaders_map.push_back(std::make_pair(c.first, c.second));
			}
		}
		else
		{
			_EXCEPTION("Cannot find " + channel_id + " passes config table");
		}
	}

	return proxy_entities;
}

void RenderingChannels::unregisterFromQueues(mage::core::Entitygraph& p_entitygraph,
												mage::core::Entity* p_entity,
												const std::unordered_map<std::string, Entity*>& p_proxies)
{
	for (const auto& rend_proxy_entity : p_proxies)
	{
		p_entitygraph.remove(rend_proxy_entity.second->getId());		
	}

	/////////////////////////////////////////////////////
	// IF HAS SKINING ANIMATION
	// if needed, clear vshaders ref on anim aspect of scenegraph entity
	if (p_entity->hasAspect(core::animationsAspect::id))
	{
		auto& entity_animations_aspect{ p_entity->aspectAccess(core::animationsAspect::id) };
		entity_animations_aspect.getComponent<std::vector<std::pair<std::string, Shader>*>>("target_vshaders")->getPurpose().clear();
	}
}
