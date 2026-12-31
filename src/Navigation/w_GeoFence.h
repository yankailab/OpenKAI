#ifndef OPENKAI_NAVIGATION_W_GEO_FENCE_H
#define OPENKAI_NAVIGATION_W_GEO_FENCE_H

#include "../Protocol/w_JSONBase.h"

#include <mutex>
#include <vector>

namespace kai
{
	enum GeoFenceType
	{
		GeoFenceCircle = 0,
		GeoFencePolygon = 1,
	};

	struct GeoFenceStatus
	{
		bool m_bValid = false;
		bool m_bCurrentBreach = false;
		bool m_bPredictedBreach = false; // endpoint outside, or forward segment exits the polygon
		// false also permits an outside rover progressing toward re-entry
		bool m_bTurnRequired = false;
		float m_attackDeg = 0; // signed incidence from the outward normal; positive clockwise
		float m_reflectedHdgDeg = 0; // navigation heading, 0 = north, 90 = east
		float m_turnDeg = 0; // shortest turn to m_reflectedHdgDeg, positive right, negative left
	};

	class w_GeoFence : public w_ModuleBase
	{
	public:
		w_GeoFence();
		~w_GeoFence() override;

		virtual bool loadConfig(void) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool start(void) override;
		virtual void console(void *pConsole) override;
		virtual void jsonCmd(const json &request, void *pJSONBase) override;

		virtual bool saveConfig(bool bExport) override;

		virtual GeoFenceType getType(void);
		// Evaluates immediately; no fence worker tick is required before reading status.
		void setPosHdg(const Vector2d &vP, float hdgDeg); // lat lon
		void setPolygon(const vector<vector<double> > &vvCoord);
		// current OR predicted breach; use getStatus().m_bTurnRequired for recovery
		bool bBreach(void);
		GeoFenceStatus getStatus(void); // coherent snapshot; check m_bValid before navigating
		void getP(Vector2d *pP, Vector2d *pPnext);

	private:
		virtual void sendFence(void);
		virtual void updateFencePolygon(void);
		void evaluateFencePolygon(void); // caller holds m_fenceMutex
		virtual void update(void) override;

		static void *getUpdate(void *pInstance)
		{
			(static_cast<w_GeoFence *>(pInstance))->update();
			return nullptr;
		}

	protected:
		GeoFenceType m_type = GeoFencePolygon;
		std::mutex m_fenceMutex;
		GeoFenceStatus m_status;

		float m_estD = 1;
		float m_hdg = 0;
		Vector2d m_vP = Vector2d::Zero(); // vehicle current position, lat, lon order
		Vector2d m_vPnext = Vector2d::Zero(); // vehicle estimated next position
		vector<vector<double> > m_vPolygon;

		w_JSONBase *m_pJb = nullptr;
	};

}
#endif
