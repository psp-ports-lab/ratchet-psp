/* La única función de SystemCtrl (custom firmware) que usa el inicio, para no depender de libpspsystemctrl_user: algunos PSPSDK no la traen. */
	.set noreorder
#include "pspimport.s"
	IMPORT_START "SystemCtrlForUser",0x40090000
	IMPORT_FUNC "SystemCtrlForUser",0x2D10FB28,sctrlKernelLoadExecVSHWithApitype
