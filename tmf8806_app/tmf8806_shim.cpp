/*****************************************************************************
* Copyright (c) [2026] ams-OSRAM AG                                          *
* All rights are reserved.                                                   *
*                                                                            *
* FOR FULL LICENSE TEXT SEE LICENSE.TXT                                      *
******************************************************************************/
#include <pico/stdio.h>		//getchar_timeout_us()
#include <string.h>			//memcpy()
#include "tmf8806_shim.h"
#include "tmf8806.h"


/* Timeout for blocking read on USB : 1 second */
#define USB_TIMEOUT_US	1000000


static uint8_t			tmf8806Buf[64];

/* i2c instance to be used for tmf8806 */
static i2c_inst_t *		tmf8806I2c = NULL;

#ifndef	__LOG_H__
char					logMsg[LOG_MSG_SZ];
#endif


void delayInMicroseconds(uint32_t wait) {
	sleep_us((uint64_t)wait);
}

uint32_t getSysTick(void) {
	return (uint32_t)get_absolute_time();
}

void enablePinHigh(void * dptr) {
	(void)dptr; // not used here
	setPinHigh(TMF8806_ENABLE_GP);
}

void enablePinLow(void * dptr) {
	(void)dptr; // not used here
	setPinLow(TMF8806_ENABLE_GP);
}

void i2cOpen(void * dptr, uint i2cClockSpeedInHz) {
	if (dptr == I2C_ID0) {
		gpio_set_function(I2C_SDA0_GP, GPIO_FUNC_I2C);
		gpio_set_function(I2C_SCL0_GP, GPIO_FUNC_I2C);
		gpio_pull_up(I2C_SDA0_GP);
		gpio_pull_up(I2C_SCL0_GP);
	} else if (dptr == I2C_ID1) {
		gpio_set_function(I2C_SDA1_GP, GPIO_FUNC_I2C);
		gpio_set_function(I2C_SCL1_GP, GPIO_FUNC_I2C);
		gpio_pull_up(I2C_SDA1_GP);
		gpio_pull_up(I2C_SCL1_GP);
	} else {
		sprintf(logMsg, "i2cOpen() failed: %p differs from %p and %p", dptr, I2C_ID0, I2C_ID1);
		logPrint(logMsg);
		return;
	}
	tmf8806I2c = (i2c_inst_t *)dptr;
	i2c_init(tmf8806I2c, i2cClockSpeedInHz);
}

void i2cClose(void * dptr) {
	(void)dptr; // not used here
	i2c_deinit(tmf8806I2c);
	if (tmf8806I2c == I2C_ID0) {
		gpio_deinit(I2C_SDA0_GP);
		gpio_deinit(I2C_SCL0_GP);
		gpio_disable_pulls(I2C_SDA0_GP);
		gpio_disable_pulls(I2C_SCL0_GP);
	} else {
		gpio_deinit(I2C_SDA1_GP);
		gpio_deinit(I2C_SCL1_GP);
		gpio_disable_pulls(I2C_SDA1_GP);
		gpio_disable_pulls(I2C_SCL1_GP);
	}
	tmf8806I2c = NULL;
}

int8_t tmf8806ReadQuadHistogram(void * dptr, uint8_t slaveAddr, uint8_t * buffer) {
	return i2cRxReg(dptr, slaveAddr, TMF8806_COM_RESULT_NUMBER, 128, buffer);
}

/*
 *	Write 'txData' buffer of 'toTx' bytes to 'regAddr' register of 'slaveAddr' i2c address
 *	If 'toTx' is 0, write only the register address to the device (no data) and keep the bus open (no Stop) for a subsequent read operation
 *	Return I2C_SUCCESS when successfully transmitted, else an error code
 */
static int8_t i2cTxOnly(uint8_t logLevel, uint8_t slaveAddr, uint8_t regAddr, uint16_t toTx, const uint8_t * txData) {
	if (logLevel & TMF8806_LOG_LEVEL_I2C) {
		int iLog = sprintf(logMsg, "I2C-TX(0x%x) tx=%u 0x%x", slaveAddr, toTx + 1U, regAddr);	// toTx+1 for regAddr
		if (logLevel >= TMF8806_LOG_LEVEL_DEBUG) {
			uint16_t		dumpTx = toTx;
			const uint8_t *	dump = txData;
			while (dumpTx--) {
				iLog += sprintf(&logMsg[iLog], " 0x%x", *dump);
				dump++;
			}
		}
		logPrint(logMsg);
	}

	if (toTx) {
		/* Usage of tmf8806Buf is needed as
			i2c_write_blocking(tmf8806I2c, slaveAddr, &regAddr, 1, true)
			+ i2c_write_blocking(tmf8806I2c, slaveAddr, txData, (size_t)toTx, false)
			is failing on Pico, so we need to combine both writes into one buffer and send it in one go
		*/
		if (toTx >= sizeof(tmf8806Buf)) {
			sprintf(logMsg, "i2cTxOnly(): %u exceeds buffer size of %u", toTx, sizeof(tmf8806Buf) - 1);
			logPrint(logMsg);
			return I2C_ERR_DATA_TOO_LONG;
		}
		tmf8806Buf[0] = regAddr;
		memcpy(&tmf8806Buf[1], txData, (size_t)toTx);
		toTx++;	// +1 for regAddr
		if (i2c_write_blocking(tmf8806I2c, slaveAddr, tmf8806Buf, (size_t)toTx, true) != (int)toTx) {
			sprintf(logMsg, "i2c_write(%u) error", toTx);
			logPrint(logMsg);
			return I2C_ERR_DATA_NAK;
		}
	} else {
		if (i2c_write_blocking(tmf8806I2c, slaveAddr, &regAddr, 1, true) != 1) {
			sprintf(logMsg, "i2c_write(0x%02X) error", regAddr);
			logPrint(logMsg);
			return I2C_ERR_OTHER;
		}
	}
	return I2C_SUCCESS;
}

/*
 *	Read 'toRx' bytes in 'rxData' buffer from 'slaveAddr' i2c address
 *	Return I2C_SUCCESS when successfully received, else an error code
 */
static int8_t i2cRxOnly(uint8_t logLevel, uint8_t slaveAddr, uint16_t toRx, uint8_t * rxData) {
	if (i2c_read_blocking(tmf8806I2c, slaveAddr, rxData, (size_t)toRx, false) != (int)toRx) {
		sprintf(logMsg, "i2cRead(%u) error", toRx);
		logPrint(logMsg);
		return I2C_ERR_TIMEOUT;
	}
	if (logLevel & TMF8806_LOG_LEVEL_I2C) {
		int iLog = sprintf(logMsg, "I2C-RX(0x%x) toRx=%u", slaveAddr, toRx);
		if (logLevel >= TMF8806_LOG_LEVEL_DEBUG) {
			uint16_t		dumpRx = toRx;
			const uint8_t *	dump = rxData;
			while (dumpRx--) {
				iLog += sprintf(&logMsg[iLog], " 0x%x", *dump);
				dump++;
			}
		}
		logPrint(logMsg);
	}
	return I2C_SUCCESS;
}

/*
 *	Write 'txData' buffer of 'toTx' bytes to 'regAddr' register of 'slaveAddr' i2c address
 *	Return I2C_SUCCESS when successfully transmitted, else an error code
 */
int8_t i2cTxReg(void * dptr, uint8_t slaveAddr, uint8_t regAddr, uint16_t toTx, const uint8_t * txData) {
	return i2cTxOnly(((tmf8806Driver *)dptr)->logLevel, slaveAddr, regAddr, toTx, txData);
}

/*
 *	Read 'toRx' bytes in 'rxData' buffer from 'regAddr' register of 'slaveAddr' i2c address
 *	Return I2C_SUCCESS when successfully received, else an error code
 */
int8_t i2cRxReg(void * dptr, uint8_t slaveAddr, uint8_t regAddr, uint16_t toRx, uint8_t * rxData) {
	uint8_t	logLevel = ((tmf8806Driver *)dptr)->logLevel;
	int8_t	res = i2cTxOnly(logLevel, slaveAddr, regAddr, 0, NULL);
	if (res == I2C_SUCCESS)
		res = i2cRxOnly(logLevel, slaveAddr, toRx, rxData);
	return res;
}

/*
 *	If 'toTx' is non-zero, write 'txData' buffer (starting with the register address) of 'toTx' bytes to 'slaveAddr' i2c address
 *	If 'toRx' is non-zero, read 'toRx' bytes in 'rxData' buffer from 'slaveAddr' i2c address
 *	Return I2C_SUCCESS when successfully transmitted, else an error code
 */
int8_t i2cTxRx(void * dptr, uint8_t slaveAddr, uint16_t toTx, const uint8_t * txData, uint16_t toRx, uint8_t * rxData) {
	uint8_t	logLevel = ((tmf8806Driver *)dptr)->logLevel;
	int8_t	res = I2C_SUCCESS;
	if (toTx)
		res = i2cTxOnly(logLevel, slaveAddr, *txData, toTx-1, txData+1);
	if (toRx && (res == I2C_SUCCESS))
		res = i2cRxOnly(logLevel, slaveAddr, toRx, rxData);
	return res;
}

void inputOpen(uint32_t baudrate) {
	(void)baudrate; // not used here
}

void inputClose(void) {
}

int8_t inputGetKey(char *c) {
	int		value;
	if ((value = getchar_timeout_us(USB_TIMEOUT_US)) > PICO_OK) {
		//printf("[0x%X] ", value);
		*c = (char)value;
		return 1;
	} else if ((value != PICO_OK) && (value != PICO_ERROR_TIMEOUT)) {
		sprintf(logMsg, "inputGetKey() error %d", value);
		logPrint(logMsg);
	} /*else      // PICO_OK or PICO_ERROR_TIMEOUT
		printf(".");*/
	return 0;
}

void pinOutput(uint8_t pin) {
	/* Define a pin as output */
	gpio_init((uint)pin);
	gpio_set_dir((uint)pin, GPIO_OUT);
}

void pinInput(uint8_t pin) {
	/* Define a pin as input */
	gpio_init((uint)pin);
	gpio_set_dir((uint)pin, GPIO_IN);
}

void setPinHigh(uint8_t pin) {
	gpio_put((uint)pin, 1);
}

void setPinLow(uint8_t pin) {
	gpio_put((uint)pin, 0);
}

void tmf8806ScaleAndPrintHistogram(void * dptr, uint8_t histType, uint8_t id, uint8_t * data, uint8_t scale) {
	int		iLog;
	(void)dptr;		// unused in this implementation
	switch (histType) {
	case TMF8806_DIAG_HIST_ALG_PILEUP:		// Pileup histogram
		// pileup == 4x 1histogram, shift bin-content by 1
		iLog = sprintf(logMsg, "#TGPUC");
		break;
	case TMF8806_DIAG_HIST_ALG_PU_TDC_SUM:	// SUM histogram
		// sum = 1x histogram, shift bin-content by 2
		iLog = sprintf(logMsg, "#SUM");
		break;
	case TMF8806_DIAG_HIST_ELECTRICAL_CAL:
		// 5 histograms
		iLog = sprintf(logMsg, "#CI");
		break;
	case TMF8806_DIAG_HIST_PROXIMITY:
		// 5 histograms
		iLog = sprintf(logMsg, "#PT");
		break;
	case TMF8806_DIAG_HIST_DISTANCE:
		// 5 histograms
		iLog = sprintf(logMsg, "#TG");
		break;
	default:
		iLog = sprintf(logMsg, "#UNKNOWN");
	}
	iLog += sprintf(&logMsg[iLog], " %d", (id & 0x1F) / 2);							// TDC+Channel number
	for (uint8_t i = 0; i < TMF8806_HISTOGRAM_BINS; i++, data += 2) {
		uint32_t	value = tmf8806GetUint16(data);	// little endian
		value = value << scale;						// print scaled histograms -> can become 32-bit
		iLog += sprintf(&logMsg[iLog], "%c", SEPARATOR);
		iLog += sprintf(&logMsg[iLog], "%d", value);
	}
	logPrint(logMsg);
}
