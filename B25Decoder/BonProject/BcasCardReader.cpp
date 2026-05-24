// BcasCardReader.cpp: B-CASカードリーダクラス
//
/////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "BonSDK.h"
#include <stdexcept>
#include <memory>
#include "BcasCardReader.h"


#ifdef _MSC_VER
#pragma comment(lib, "WinScard.lib")
#endif


/////////////////////////////////////////////////////////////////////////////
// ファイルローカル定数設定
/////////////////////////////////////////////////////////////////////////////

// デバイス名
#define DEVICENAME	TEXT("B-CAS 汎用スマートカードリーダ")


/////////////////////////////////////////////////////////////////////////////
// 汎用スマートカードリーダ用 B-CASカードインタフェース実装クラス
/////////////////////////////////////////////////////////////////////////////

#ifdef _WIN32
const BONGUID CBcasCardReader::GetDeviceType(void)
{
	// デバイスのタイプを返す
	return ::BON_NAME_TO_GUID(TEXT("IHalBcasCard"));
}
#endif

const DWORD CBcasCardReader::GetDeviceName(LPTSTR lpszName)
{
	// デバイス名を返す
	if(lpszName)::_tcscpy(lpszName, DEVICENAME);

	return ::_tcslen(DEVICENAME);
}

const DWORD CBcasCardReader::GetTotalDeviceNum(void)
{
	// 利用可能なBCAS/ACASカード数を返す

	// スマートカードリーダ列挙
	if(!EnumBcasCardReader())return 0UL;

	DWORD dwBcasCardNum = 0UL;

	// 初期化試行
	for(const auto& p : m_CardReaderArray){

		SCARDHANDLE hBcasCard = 0;
		DWORD dwActiveProtocol = SCARD_PROTOCOL_UNDEFINED;

		// カードリーダに接続
		if(::SCardConnect(m_ScardContext, p.c_str(), SCARD_SHARE_SHARED, SCARD_PROTOCOL_T1, &hBcasCard, &dwActiveProtocol) == SCARD_S_SUCCESS){
			// プロトコルチェック
			if(dwActiveProtocol == SCARD_PROTOCOL_T1){
				// 初期化コマンド送信
				if(InitialSetting(hBcasCard, NULL)){
					// B-CASカード数インクリメント
					dwBcasCardNum++;
				}
			}
			// カードリーダ切断
			::SCardDisconnect(hBcasCard, SCARD_LEAVE_CARD);
		}
	}

	return dwBcasCardNum;
}

const DWORD CBcasCardReader::GetActiveDeviceNum(void)
{
	// スマートカードリーダは共用可能なため常に0を返す
	return 0UL;
}

const bool CBcasCardReader::OpenCard(void)
{
	// 一旦クローズする
	CloseCard();

	// スマートカードリーダ列挙
	if(!EnumBcasCardReader())return false;

	DWORD dwActiveProtocol;

	// 初期化試行
	for(const auto& p : m_CardReaderArray){

		SCARDHANDLE hBcasCard = 0;
		dwActiveProtocol = SCARD_PROTOCOL_UNDEFINED;

		// カードリーダに接続
		if(::SCardConnect(m_ScardContext, p.c_str(), SCARD_SHARE_SHARED, SCARD_PROTOCOL_T1, &hBcasCard, &dwActiveProtocol) == SCARD_S_SUCCESS){
			// プロトコルチェック
			if(dwActiveProtocol == SCARD_PROTOCOL_T1){
				// 初期化コマンド送信
				if(InitialSetting(hBcasCard, &m_BcasCardInfo)){
					m_hBcasCard = hBcasCard;
					hBcasCard = 0;
					m_EcmStatus.Clear();
					break;
				}
			}

			// カードリーダ切断
			if(hBcasCard){
				::SCardDisconnect(hBcasCard, SCARD_LEAVE_CARD);
			}
		}
	}

	return (m_hBcasCard)? true : false;
}

void CBcasCardReader::CloseCard(void)
{
	// カードリーダ切断
	if(m_hBcasCard){
		::SCardDisconnect(m_hBcasCard, SCARD_LEAVE_CARD);
		m_hBcasCard = 0;
		m_dwEcmError = EC_NOT_OPEN;
		m_BcasCardInfo.Clear();
		m_EcmStatus.Clear();
	}
}

const bool CBcasCardReader::IsInteractive(void)
{
	// 双方向通信の可否を返す
	return true;
}

const BYTE * CBcasCardReader::GetBcasCardID(void)
{
	// Card ID を返す
	return (m_hBcasCard)? m_BcasCardInfo.BcasCardID : NULL;
}

const BYTE * CBcasCardReader::GetInitialCbc(void)
{
	// Descrambler CBC Initial Value を返す
	return (m_hBcasCard)? m_BcasCardInfo.InitialCbc : NULL;
}

const BYTE * CBcasCardReader::GetSystemKey(void)
{
	// Descrambling System Key を返す
	return (m_hBcasCard)? m_BcasCardInfo.SystemKey : NULL;
}

const BYTE * CBcasCardReader::GetKsFromEcm(const BYTE *pEcmData, const DWORD dwEcmSize)
{
	// 「ECM Receive Command」を処理する
	if(!m_hBcasCard){
		m_dwEcmError = EC_NOT_OPEN;
		return NULL;
	}

	// ECMサイズをチェック
	if(!pEcmData || (dwEcmSize < 30UL) || (dwEcmSize > 256UL)){
		m_dwEcmError = EC_BADARGUMENT;
		return NULL;
	}

	// バッファ準備
	DWORD dwRecvSize = 0UL;
	BYTE SendData[1024];
	BYTE RecvData[1024];
	::ZeroMemory(RecvData, sizeof(RecvData));
	auto Cmd = GetScardCommand(SCARD_COMMAND::ECM_RECEIVE, m_BcasCardInfo.CasType);
	const auto CmdSize = static_cast<DWORD>(Cmd.size());

	// コマンド構築
	::CopyMemory(SendData, Cmd.data(), CmdSize);				// CLA, INS, P1, P2
	SendData[CmdSize] = (BYTE)dwEcmSize;						// COMMAND DATA LENGTH
	::CopyMemory(&SendData[CmdSize + 1], pEcmData, dwEcmSize);	// ECM
	SendData[CmdSize + dwEcmSize + 1] = 0x00U;					// RESPONSE DATA LENGTH

	// コマンド送信
	if(!TransmitCommand(m_hBcasCard, SendData, CmdSize + dwEcmSize + 2UL, RecvData, sizeof(RecvData), &dwRecvSize)){
		m_EcmStatus.Clear();
		m_dwEcmError = EC_TRANSMIT_ERROR;
		return NULL;
	}

	// サイズチェック
	if(dwRecvSize < 22UL){
		m_EcmStatus.Clear();
		m_dwEcmError = EC_TRANSMIT_ERROR;
		return NULL;
	}

	// レスポンス解析
	::CopyMemory(m_EcmStatus.KsData, &RecvData[6], sizeof(m_EcmStatus.KsData));

	// リターンコード解析
	switch(((WORD)RecvData[4] << 8) | (WORD)RecvData[5]){
		// 購入済み: 視聴中
		case 0x0200U :	// 後払いPPV
		case 0x0400U :	// 前払いPPV
		case 0x0800U :	// ティア

		// 購入可: プレビュー中
		case 0x4480U :	// 後払いPPV
		case 0x4280U :	// 前払いPPV
			m_dwEcmError = EC_NO_ERROR;
			return m_EcmStatus.KsData;

		// 上記以外(視聴不可)
		default :
			m_dwEcmError = EC_NOT_CONTRACTED;
			return NULL;
	}
}

const DWORD CBcasCardReader::GetEcmError(void)
{
	// ECM処理エラーコードを返す
	return m_dwEcmError;
}

const bool CBcasCardReader::SendEmmSection(const BYTE *pEmmData, const DWORD dwEmmSize)
{
	// 「EMM Receive Command」を処理する
	if(!m_hBcasCard)return false;

	// EMMサイズをチェック
	if(!pEmmData || (dwEmmSize < 17UL) || (dwEmmSize > 263UL))return false;

	// バッファ準備
	DWORD dwRecvSize = 0UL;
	BYTE SendData[1024];
	BYTE RecvData[1024];
	::ZeroMemory(RecvData, sizeof(RecvData));
	auto Cmd = GetScardCommand(SCARD_COMMAND::EMM_RECEIVE, m_BcasCardInfo.CasType);
	const auto CmdSize = static_cast<DWORD>(Cmd.size());

	// コマンド構築
	::CopyMemory(SendData, Cmd.data(), CmdSize);				// CLA, INS, P1, P2
	SendData[CmdSize] = (BYTE)dwEmmSize;						// COMMAND DATA LENGTH
	::CopyMemory(&SendData[CmdSize + 1], pEmmData, dwEmmSize);	// EMM
	SendData[CmdSize + dwEmmSize + 1] = 0x00U;					// RESPONSE DATA LENGTH

	// コマンド送信
	if(!TransmitCommand(m_hBcasCard, SendData, CmdSize + dwEmmSize + 2UL, RecvData, sizeof(RecvData), &dwRecvSize))return false;

	// サイズチェック
	if(dwRecvSize != 8UL)return false;

	// リターンコード解析
	switch(((WORD)RecvData[4] << 8) | (WORD)RecvData[5]){
		case 0x2100U :	// 正常終了
			return true;

		case 0xA102U :	// 非運用(運用外プロトコル番号)
		case 0xA107U :	// セキュリティエラー(EMM改ざんエラー)
			return false;

		// 上記以外(例外)
		default :
			return false;
	}
}

const WORD CBcasCardReader::GetPowerCtrlInfo(POWERCTRLINFO *pPowerCtrlInfo)
{
	// 通電制御情報を取得する
	if(!m_hBcasCard)return 0U;

	// バッファ準備
	DWORD dwRecvSize = 0UL;
	BYTE RecvData[1024];
	::ZeroMemory(RecvData, sizeof(RecvData));
	std::vector<BYTE> Cmd = GetScardCommand(SCARD_COMMAND::POWER_ON_CONTROL, m_BcasCardInfo.CasType);
	const auto CmdSize = static_cast<DWORD>(Cmd.size());

	// コマンド送信
	if(!TransmitCommand(m_hBcasCard, Cmd.data(), CmdSize, RecvData, sizeof(RecvData), &dwRecvSize))return 0U;

	// 受信サイズチェック
	if(dwRecvSize != 20UL)return 0U;

	// リターンコード解析
	if((((WORD)RecvData[4] << 8) | (WORD)RecvData[5]) != 0x2100U)return 0U;

	// レスポンス解析
	const WORD wInfoNum = (WORD)RecvData[7] + 1U;
	if(!pPowerCtrlInfo)return wInfoNum;		// 引数がNULLのときは必要なバッファ数を返す

	CTsTime TsTime;

	for(WORD wIndex = 0U ; wIndex < wInfoNum ; wIndex++){
		// コマンド設定
		Cmd[5] = (BYTE)wIndex;

		// コマンド送信
		if(!TransmitCommand(m_hBcasCard, Cmd.data(), CmdSize, RecvData, sizeof(RecvData), &dwRecvSize))return 0U;

		// 受信サイズチェック
		if(dwRecvSize != 20UL)return 0U;

		// リターンコード解析
		if((((WORD)RecvData[4] << 8) | (WORD)RecvData[5]) != 0x2100U)return 0U;

		// レスポンス解析
		TsTime.ClearTime();
		CAribTime::SplitAribMjd(((WORD)RecvData[9] << 8) | (WORD)RecvData[10], &TsTime.wYear, &TsTime.wMonth, &TsTime.wDay, &TsTime.wDayOfWeek);
		TsTime -= (DWORD)RecvData[11] * 24UL * 60UL * 60UL;
		pPowerCtrlInfo[wIndex].stStartTime = TsTime;
		TsTime += (DWORD)RecvData[12] * 24UL * 60UL * 60UL;
		pPowerCtrlInfo[wIndex].stEndTime = TsTime;
		pPowerCtrlInfo[wIndex].byDurTime = RecvData[13];
		pPowerCtrlInfo[wIndex].wNtID = (((WORD)RecvData[14] << 8) | (WORD)RecvData[15]);
		pPowerCtrlInfo[wIndex].wTsID = (((WORD)RecvData[16] << 8) | (WORD)RecvData[17]);
	}

	return wInfoNum;
}

CBcasCardReader::CBcasCardReader(IBonObject *pOwner)
	: CBonObject(pOwner)
{
	// リソースマネージャコンテキスト確立
	if(::SCardEstablishContext(SCARD_SCOPE_USER, NULL, NULL, &m_ScardContext) != SCARD_S_SUCCESS){
		m_ScardContext = 0;
	}
}

CBcasCardReader::~CBcasCardReader(void)
{
	CloseCard();

	// リソースマネージャコンテキストの開放
	if(m_ScardContext)::SCardReleaseContext(m_ScardContext);
}

const bool CBcasCardReader::EnumBcasCardReader(void)
{
	// カードリーダを列挙する
	DWORD dwBuffSize = 0UL;

	// バッファサイズ取得
	if(::SCardListReaders(m_ScardContext, NULL, NULL, &dwBuffSize) != SCARD_S_SUCCESS)return false;

	// バッファ確保
	std::unique_ptr<TCHAR[]> szReaders(new TCHAR[dwBuffSize]);

	// カードリーダ列挙
	if(::SCardListReaders(m_ScardContext, NULL, szReaders.get(), &dwBuffSize) != SCARD_S_SUCCESS)return false;

	// カードリーダ名保存
	LPTSTR lpszCurReader = szReaders.get();
	m_CardReaderArray.clear();

	while(*lpszCurReader){
		m_CardReaderArray.emplace_back(lpszCurReader);
		lpszCurReader += ::_tcslen(lpszCurReader) + 1;
	}

	return (m_CardReaderArray.size())? true : false;
}

const bool CBcasCardReader::TransmitCommand(const SCARDHANDLE hBcasCard, const BYTE *pSendData, const DWORD dwSendSize, BYTE *pRecvData, const DWORD dwMaxRecv, DWORD *pdwRecvSize)
{
	DWORD dwRecvSize = dwMaxRecv;

	// データ送受信
	DWORD dwReturn = ::SCardTransmit(hBcasCard, SCARD_PCI_T1, pSendData, dwSendSize, NULL, pRecvData, &dwRecvSize);

	// 受信サイズ格納
	if(pdwRecvSize)*pdwRecvSize = dwRecvSize;

	return (dwReturn == SCARD_S_SUCCESS)? true : false;
}

const bool CBcasCardReader::InitialSetting(const SCARDHANDLE hBcasCard, TAG_BCASCARDINFO *pBcasCardInfo)
{
	// 「Initial Setting Conditions Command」を処理する
	if(!hBcasCard)return false;

	// バッファ準備
	DWORD dwRecvSize = 0UL;
	BYTE RecvData[1024];
	::ZeroMemory(RecvData, sizeof(RecvData));
	auto CasType = DetectCasType(hBcasCard);
	auto Cmd = GetScardCommand(SCARD_COMMAND::INITIAL_SETTING, CasType);
	const auto CmdSize = static_cast<DWORD>(Cmd.size());

	// コマンド送信
	if(!TransmitCommand(hBcasCard, Cmd.data(), CmdSize, RecvData, sizeof(RecvData), &dwRecvSize))return false;

	// 受信サイズチェック
	if(dwRecvSize < 56UL)return false;

	if(pBcasCardInfo){
		// レスポンス解析
		pBcasCardInfo->CasType = CasType;
		::CopyMemory(pBcasCardInfo->BcasCardID, &RecvData[8],   6UL);	// +8	Card ID
		::CopyMemory(pBcasCardInfo->SystemKey,  &RecvData[16], 32UL);	// +16	Descrambling system key
		::CopyMemory(pBcasCardInfo->InitialCbc, &RecvData[48],  8UL);	// +48	Descrambler CBC initial value
	}

	return true;
}

const std::vector<BYTE>& CBcasCardReader::GetScardCommand(SCARD_COMMAND eScardCmd, CAS_TYPE eCasType)
{
	// BCAS/ACASの処理コマンドを返す

	static const std::vector<std::vector<BYTE>> InitialSettingConditions{
		{0x90U, 0x30U, 0x00U, 0x00U, 0x00U},	// BCAS
		{0x90U, 0x30U, 0x00U, 0x02U, 0x00U},	// ACAS
	};
	static const std::vector<std::vector<BYTE>> PowerOnControlInformationRequests{
		{0x90U, 0x80U, 0x00U, 0x00U, 0x01U, 0x00U, 0x00U},	// BCAS
		{0x90U, 0x80U, 0x00U, 0x01U, 0x01U, 0x00U, 0x00U},	// ACAS
	};
	static const std::vector<std::vector<BYTE>> EcmReceives{
		{0x90U, 0x34U, 0x00U, 0x00U},	// BCAS
		{0x90U, 0x34U, 0x00U, 0x02U},	// ACAS
	};
	static const std::vector<std::vector<BYTE>> EmmReceives{
		{0x90U, 0x36U, 0x00U, 0x00U},	// BCAS
		{0x90U, 0x36U, 0x00U, 0x01U},	// ACAS (未確認)
	};

	auto idx = static_cast<int>(eCasType);
	switch(eScardCmd){
		case SCARD_COMMAND::INITIAL_SETTING:
			return InitialSettingConditions.at(idx);
		case SCARD_COMMAND::POWER_ON_CONTROL:
			return PowerOnControlInformationRequests.at(idx);
		case SCARD_COMMAND::ECM_RECEIVE:
			return EcmReceives.at(idx);
		case SCARD_COMMAND::EMM_RECEIVE:
			return EmmReceives.at(idx);
	}

	throw std::runtime_error("Invalid SCARD_COMMAND value");
}

CBcasCardReader::CAS_TYPE CBcasCardReader::DetectCasType(const SCARDHANDLE hBcasCard)
{
	// ATRからCAS形式を判定する

	BYTE RecvData[1024];
	DWORD dwRecvSize = sizeof(RecvData);
	::ZeroMemory(RecvData, sizeof(RecvData));

	if(::SCardStatus(hBcasCard, NULL, NULL, NULL, NULL, RecvData, &dwRecvSize) == SCARD_S_SUCCESS){
		// BCAS ATR : 3B F0 12 00 FF 91 81 B1 7C 45 1F 01 9B
		// CCAS ATR : 3B F0 12 00 FF 91 81 B1 7C 45 1F 03 99
		// ACAS ATR : 3B F0 13 00 FF 91 81 B1 FE 46 1F 03 19
		if(dwRecvSize >= 13 &&
			RecvData[0] == 0x3B &&
			RecvData[1] == 0xF0 &&
			RecvData[2] == 0x13 &&
			RecvData[8] == 0xFE
		){
			return CAS_TYPE::ACAS;
		}
	}

	// ACASでない場合はBCASとみなす
	return CAS_TYPE::BCAS;
}
