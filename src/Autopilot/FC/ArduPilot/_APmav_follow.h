#ifndef OpenKAI_src_Autopilot_FC_ArduPilot__APmav_follow_H_
#define OpenKAI_src_Autopilot_FC_ArduPilot__APmav_follow_H_

#include "../../../Tracker/w_TrackerBase.h"
#include "../../../DataObject/d_BBoxStream.h"
#include "../../../Filter/Median.h"
#include "../../../Filter/Average.h"
#include "../../../Filter/Predict.h"
#include "../../../Control/PID.h"
#include "../../../Utility/utilTime.h"
#include "_APmav_move.h"

namespace kai
{

	struct FOLLOW_TARGET_FILT
	{
		Median<float> m_med;
		Predict<float> m_pred;
		int m_nWmed = 3;
		float m_kTpred = 0.0f;

		bool init(int nWmed, float kT)
		{
			m_nWmed = std::max(nWmed, 3);
			m_kTpred = kT;
			IF_F(!m_med.init(m_nWmed));
			IF_F(!m_pred.init(m_kTpred));

			return true;
		}

		void reset(void)
		{
			m_med.reset();
			m_pred.reset();
		}

		float update(float v, float dT)
		{
			return m_pred.update(m_med.update(v), dT);
		}
	};

	class _APmav_follow : public _APmav_move
	{
	public:
		_APmav_follow();
		~_APmav_follow();

		virtual bool loadConfig(void) override;
		bool saveConfig(bool bExport) override;
		virtual bool link(InstanceMgr *pM) override;
		virtual bool check(void);
		virtual bool start(void);
		virtual void update(void);
		virtual void console(void *pConsole);
		virtual void draw(void *pMat);

	protected:
		virtual void onPause(void);

		virtual void clearPID(void);
		virtual void updatePID(void);
		virtual bool updateTarget(void);
		virtual bool findTarget(void);
		bool readTargetObjects(d_BBoxStream *pStreamin, vector<BBOX_OBJ> &vObjects, Vector3f &vDim);
		bool bTargetFresh(const BBOX_OBJ &object, uint64_t tNow) const;
		static bool getTargetBB(const BBOX_OBJ &object, const Vector3f &vDim, Vector4f &vBB);
		static void *getUpdate(void *This)
		{
			((_APmav_follow *)This)->update();
			return NULL;
		}

	protected:
		d_BBoxStream *m_pBBin = nullptr;
		d_BBoxStream *m_pBBtrackin = nullptr;
		uint64_t m_tTargetUpdate = 0;
		uint64_t m_tLastDetection = 0;
		uint64_t m_tTrackStart = 0;
		uint64_t m_tTrackWatermark = 0;
		w_TrackerBase *m_pTracker = nullptr;
		TIME_OUT m_tOutTargetNotFound;
		bool m_bTarget = false;
		Vector4f m_vTargetBB = Vector4f::Zero();
		int m_iClass = -1;

		// Target detection pos filter
		FOLLOW_TARGET_FILT m_fX;
		FOLLOW_TARGET_FILT m_fY;
		FOLLOW_TARGET_FILT m_fZ;
		FOLLOW_TARGET_FILT m_fH;

		// PID control
		// make sure var and sp are in the same coordinate unit
		Vector4f m_vPvar = Vector4f::Zero(); // variable in pitch, roll, alt, yaw (NEDH)
		Vector4f m_vPsp = Vector4f::Zero();	 // correspondent set point
		Vector4f m_vSpd = Vector4f::Zero();	 // PID output that goes into speed ctrl
		uint64_t m_tLastPIDupdate = 0;

		PID *m_pPitch = nullptr;
		PID *m_pRoll = nullptr;
		PID *m_pAlt = nullptr;
		PID *m_pYaw = nullptr;

		// Gimbal mount
		AP_MOUNT m_apMount;
	};

}
#endif
