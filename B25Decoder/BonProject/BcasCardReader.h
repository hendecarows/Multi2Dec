// BcasCardReader.h: B-CASカードリーダクラス
//
/////////////////////////////////////////////////////////////////////////////

#pragma once

#include <vector>
#include <string>
#ifdef _WIN32
#include <WinScard.h>
#else
#include "MyWinScard.h"
using namespace MyWinScard;
#endif


/////////////////////////////////////////////////////////////////////////////
// 汎用スマートカードリーダ用 B-CASカードインタフェース実装クラス
/////////////////////////////////////////////////////////////////////////////

class CBcasCardReader :	public CBonObject,
						public IHalDevice,
						public IHalBcasCard
{
public:
// CBonObject
	DECLARE_IBONOBJECT(CBcasCardReader)

// IHalDevice
#ifdef _WIN32
	virtual const BONGUID GetDeviceType(void);
#endif
	virtual const DWORD GetDeviceName(LPTSTR lpszName);
	virtual const DWORD GetTotalDeviceNum(void);
	virtual const DWORD GetActiveDeviceNum(void);

// IHalBcasCard
	virtual const bool OpenCard(void);
	virtual void CloseCard(void);
	virtual const bool IsInteractive(void);
	virtual const BYTE * GetBcasCardID(void);
	virtual const BYTE * GetInitialCbc(void);
	virtual const BYTE * GetSystemKey(void);
	virtual const BYTE * GetKsFromEcm(const BYTE *pEcmData, const DWORD dwEcmSize);
	virtual const DWORD GetEcmError(void);
	virtual const bool SendEmmSection(const BYTE *pEmmData, const DWORD dwEmmSize);
	virtual const WORD GetPowerCtrlInfo(POWERCTRLINFO *pPowerCtrlInfo);

// CBcasCardReader
	CBcasCardReader(IBonObject *pOwner);
	virtual ~CBcasCardReader(void);

protected:
	enum class CAS_TYPE
	{
		BCAS,
		ACAS,
	};

	enum class SCARD_COMMAND
	{
		INITIAL_SETTING,
		POWER_ON_CONTROL,
		ECM_RECEIVE,
		EMM_RECEIVE,
	};

	struct TAG_BCASCARDINFO
	{
		CAS_TYPE CasType = CAS_TYPE::BCAS;	// CasType;
		BYTE BcasCardID[6] = {};			// Card ID
		BYTE SystemKey[32] = {};			// Descrambling system key
		BYTE InitialCbc[8] = {};			// Descrambler CBC initial value

		void Clear()
		{
			CasType = CAS_TYPE::BCAS;
			::ZeroMemory(BcasCardID, sizeof(BcasCardID));
			::ZeroMemory(SystemKey, sizeof(SystemKey));
			::ZeroMemory(InitialCbc, sizeof(InitialCbc));
		}
	} m_BcasCardInfo;

	struct TAG_ECMSTATUS
	{
		BYTE KsData[16] = {};		// Ks Odd + Even

		void Clear()
		{
			::ZeroMemory(KsData, sizeof(KsData));
		}
	} m_EcmStatus;

	const bool EnumBcasCardReader(void);
	const bool TransmitCommand(const SCARDHANDLE hBcasCard, const BYTE *pSendData, const DWORD dwSendSize, BYTE *pRecvData, const DWORD dwMaxRecv, DWORD *pdwRecvSize = NULL);
	const bool InitialSetting(const SCARDHANDLE hBcasCard, TAG_BCASCARDINFO *pBcasCardInfo);
	const std::vector<BYTE>& GetScardCommand(SCARD_COMMAND eCmd, CAS_TYPE eCasType);
	CAS_TYPE DetectCasType(const SCARDHANDLE hBcasCard);

	SCARDCONTEXT m_ScardContext = 0;
	SCARDHANDLE m_hBcasCard = 0;

#ifdef _UNICODE
	std::vector<std::wstring> m_CardReaderArray;
#else
	std::vector<std::string> m_CardReaderArray;
#endif

	DWORD m_dwEcmError = EC_NOT_OPEN;
};
