/* La única función de KUBridge (custom firmware) que usa el port, para no depender de libpspkubridge: algunos PSPSDK no la traen. */
	.set noreorder
#include "pspimport.s"
	IMPORT_START "KUBridge",0x40090000
	IMPORT_FUNC "KUBridge",0x4C25EA72,kuKernelLoadModule

/* Y la de SystemCtrl que lanza otro programa (cine/partida.h), por lo mismo. */
	IMPORT_START "SystemCtrlForUser",0x40090000
	IMPORT_FUNC "SystemCtrlForUser",0x2D10FB28,sctrlKernelLoadExecVSHWithApitype
