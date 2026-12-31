#ifndef OPENKAI_UI_VIEWER_SELECTABLE_OCT_GRID_SOURCES_H
#define OPENKAI_UI_VIEWER_SELECTABLE_OCT_GRID_SOURCES_H

#include "../../DataObject/d_PCLFrame.h"
#include "../../DataObject/d_LineFrame.h"
#include "../../Universe/Grid/w_SelectableOctGridPCL.h"

#include <string>
#include <vector>

namespace kai
{
	struct VIEWER_SOURCE_STYLE
	{
		string m_name;
		bool m_bVisible = true;
		Vector4f m_matCol = {1, 1, 1, 1};
		float m_matLineWidth = 1;
	};

	struct VIEWER_GEOMETRY_SOURCE : VIEWER_SOURCE_STYLE
	{
		d_PCLFrame *m_pPCLFramein = nullptr;
		d_LineFrame *m_pLineFramein = nullptr;
		int m_nP = 0;
		int m_nL = 0;
		float m_matPointSize = 2;
	};

	struct VIEWER_GRID_SOURCE : VIEWER_SOURCE_STYLE
	{
		w_SelectableOctGridPCL *m_pGrid = nullptr;
		int m_nC = 0;
	};

	// Sources are resolved once at link time. Collection uses only typed pointers.
	struct SelectableOctGridSources
	{
		bool link(const json &viewerConfig, InstanceMgr *manager, int nP, int nL, int nC,
		          string &error);

		vector<VIEWER_GEOMETRY_SOURCE> m_vGeometry;
		vector<VIEWER_GRID_SOURCE> m_vGrid;
	};
}
#endif
