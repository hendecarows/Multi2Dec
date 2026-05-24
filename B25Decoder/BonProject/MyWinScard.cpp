// MyWinScard.cpp: winscard.hのラッパー関数群
//
/////////////////////////////////////////////////////////////////////////////

// Linuxのlibpcsclite-devのwinscard.hはLONGをlong、DWORDをunsigned longとしていて
// LP64環境ではかなり使い勝手が悪いのでここで差異を吸収する

#include <winscard.h>
#include "MyWinScard.h"

static_assert(sizeof(MyWinScard::SCARDCONTEXT) == sizeof(::SCARDCONTEXT));
static_assert(sizeof(MyWinScard::SCARDHANDLE) == sizeof(::SCARDHANDLE));

namespace MyWinScard
{
int SCardEstablishContext(unsigned int dwScope,
                          /*@null@*/ const void *pvReserved1,
                          /*@null@*/ const void *pvReserved2,
                          /*@out@*/ SCARDCONTEXT *phContext)
{
	return (int)::SCardEstablishContext(dwScope, pvReserved1, pvReserved2, (::SCARDCONTEXT *)phContext);
}

int SCardReleaseContext(SCARDCONTEXT hContext)
{
	return (int)::SCardReleaseContext(hContext);
}

int SCardConnect(SCARDCONTEXT hContext,
                 LPCSTR szReader,
                 unsigned int dwShareMode,
                 unsigned int dwPreferredProtocols,
                 /*@out@*/ SCARDHANDLE *phCard,
                 /*@out@*/ unsigned int *pdwActiveProtocol)
{
	DWORD dwActiveProtocol = pdwActiveProtocol ? *pdwActiveProtocol : 0;
	LONG nRet = ::SCardConnect(hContext, szReader, dwShareMode, dwPreferredProtocols,
	                           (::SCARDHANDLE *)phCard, pdwActiveProtocol ? &dwActiveProtocol : NULL);
	if (pdwActiveProtocol) {
		*pdwActiveProtocol = (unsigned int)dwActiveProtocol;
	}
	return (int)nRet;
}

int SCardDisconnect(SCARDHANDLE hCard,
                    unsigned int dwDisposition)
{
	return (int)::SCardDisconnect(hCard, dwDisposition);
}

int SCardTransmit(SCARDHANDLE hCard,
                  const void *pioSendPci,
                  const BYTE *pbSendBuffer,
                  unsigned int cbSendLength,
                  /*@out@*/ void *pioRecvPci,
                  /*@out@*/ BYTE *pbRecvBuffer,
                  /*@in,out@*/ unsigned int *pcbRecvLength)
{
	if (pioSendPci || pioRecvPci) {
		return (int)SCARD_E_INVALID_PARAMETER;
	}
	DWORD cbRecvLength = pcbRecvLength ? *pcbRecvLength : 0;
	LONG nRet = ::SCardTransmit(hCard, SCARD_PCI_T1, pbSendBuffer, cbSendLength, NULL,
	                            pbRecvBuffer, pcbRecvLength ? &cbRecvLength : NULL);
	if (pcbRecvLength) {
		*pcbRecvLength = (unsigned int)cbRecvLength;
	}
	return (int)nRet;
}

int SCardListReaders(SCARDCONTEXT hContext,
                     /*@null@*/ /*@out@*/ LPCSTR mszGroups,
                     /*@null@*/ /*@out@*/ LPSTR mszReaders,
                     /*@in,out@*/ unsigned int *pcchReaders)
{
	DWORD cchReaders = pcchReaders ? *pcchReaders : 0;
	LONG nRet = ::SCardListReaders(hContext, mszGroups, mszReaders, pcchReaders ? &cchReaders : NULL);
	if (pcchReaders) {
		*pcchReaders = (unsigned int)cchReaders;
	}
	return (int)nRet;
}

int SCardStatus(SCARDHANDLE hCard,
                /*@out@*/             LPSTR mszReaderNames,
                /*@in,out,optional@*/ unsigned int *pcchReaderLen,
                /*@out,optional@*/    unsigned int *pdwState,
                /*@out,optional@*/    unsigned int *pdwProtocol,
                /*@out@*/             BYTE *pbAtr,
                /*@in,out,optional@*/ unsigned int *pcbAtrLen)
{
    DWORD cchReaderLen = pcchReaderLen ? *pcchReaderLen : 0;
    DWORD dwState = pdwState ? *pdwState : 0;
    DWORD dwProtocol = pdwProtocol ? *pdwProtocol : 0;
    DWORD cbAtrLen = pcbAtrLen ? *pcbAtrLen : 0;

    LONG nRet = ::SCardStatus(
        hCard,
        mszReaderNames,
        pcchReaderLen ? &cchReaderLen : NULL,
        pdwState ? &dwState : NULL,
        pdwProtocol ? &dwProtocol : NULL,
        pbAtr,
        pcbAtrLen ? &cbAtrLen : NULL
    );
    if (pcchReaderLen) {
        *pcchReaderLen = (unsigned int)cchReaderLen;
    }
    if (pdwState) {
        *pdwState = (unsigned int)dwState;
    }
    if (pdwProtocol) {
        *pdwProtocol = (unsigned int)dwProtocol;
    }
    if (pcbAtrLen) {
        *pcbAtrLen = (unsigned int)cbAtrLen;
    }

    return (int)nRet;
}

}
