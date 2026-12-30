/*****************************************************************************
* Copyright (c) [2027] ams-OSRAM AG                                          *
* All rights are reserved.                                                   *
*                                                                            *
* FOR FULL LICENSE TEXT SEE LICENSE.TXT                                      *
******************************************************************************/
 

#ifndef TMF8806_SHIM_H
#define TMF8806_SHIM_H

/** @file This is the shim for the raspberry pico. 
 * Any define, macro and/or function herein must be adapted to match your
 * target platform
 */

// ---------------------------------------------- includes ----------------------------------------

#include <stdio.h>					//printf()
#include <hardware/platform_defs.h>	//SYS_CLK_HZ
#include <hardware/sync.h>			//disable_interrupts(), enable_interrupts()
#include <hardware/gpio.h>
#include <hardware/i2c.h>
#include "tmf8806_regs.h"

#if defined( __cplusplus)
extern "C"
{
#endif


// ---------------------------------------------- defines -----------------------------------------

/* Pico I2C fastest speed is 100 KHz */
#define	I2C_CLK_SPEED_HZ			100000

#define I2C_ID0						i2c0
#define I2C_SDA0_GP					4		/* Pin 6 */
#define I2C_SCL0_GP					5		/* Pin 7 */
#define I2C_ID1						i2c1
//#define I2C_SDA1_GP					2		/* Pin 4 */
//#define I2C_SCL1_GP					3		/* Pin 5 */
#define I2C_SDA1_GP					6		/* Pin 9 */
#define I2C_SCL1_GP					7		/* Pin 10 */

/* Comment following GPIOs when not used */
#define TMF8806_ENABLE_GP			8		/* Pin 11 - HW activation */
#define TMF8806_GPIO0_GP			9		/* Pin 12 - If not used, connect GPIO0 to VDD for 1.8 V to 3.3 V I/O supply */
#define TMF8806_GPIO1_GP			10		/* Pin 14 - Connect GPIO1 to GND if not used */
//#define TMF8806_INT_GP				11		/* Pin 15 - Measure ready, optionnal (interrupt pin instead of i2c polling) */


// ---------------------------------------------- macros ------------------------------------------


#ifndef	__LOG_H__
#	define LOG_MSG_SZ				256

#	define logPrint(str)			printf("%s\n", str)

extern char logMsg[LOG_MSG_SZ];
#endif

/** @brief macros to cast a pointer to an address - adapt for your machine-word size */ 
#define PTR_TO_UINT(ptr)			((intptr_t)(ptr))

/** @brief macros to replace the platform specific printing */ 
#define PRINT_CHAR(c)				printf("%c", c)
#define PRINT_INT(i)				printf("%d", i)
#define PRINT_UINT(i)				printf("%u", i)
#define PRINT_UINT_HEX(i)			printf("%x", i)
#define PRINT_STR(str)				printf("%s", str)
#define PRINT_CONST_STR(str)		printf("%s", str)
#define PRINT_LN()					printf("\n")

/** Which character to use to separate the entries in printing */
#define SEPARATOR					','

/* For clock correction, insert here the number in relation to your host */
#define HOST_TICKS_PER_10_US		(SYS_CLK_HZ / 100000)	/* Number of host ticks every 10 microseconds (clk_sys = 125 MHz) */
#define TMF8806_TICKS_PER_10_US		47						/* Number of tmf8806 ticks every 10 microseconds (fCPU = 4.7 MHz) */


// ------------------------------------------ generic functions -----------------------------------

/** @brief Function to allow to wait for some time in microseconds
 *  @param[in] wait number of microseconds to wait before this function returns
 */
extern void delayInMicroseconds(uint32_t wait);

/** @brief Function returns the current sys-tick.
 * \return current system tick (granularity is host specific - see macro HOST_TICKS_PER_10_US) 
 */
extern uint32_t getSysTick(void);

/** @brief Function reads a single byte from the given address. This is only needed on 
 * systems that have special memory access methods for constant segments. Like e.g. Arduino Uno
 *  @param[in] ptr memory to read from
 * \return single byte from the given address 
 */
inline uint8_t readProgramMemoryByte(const uint8_t * ptr) {
	return *ptr;
}


/** @brief Function sets the enable pin HIGH. Note that the enable pin must be configured
 * for output (with e.g. function pinOutput)
 * @param[in] dptr ... a pointer to a data structure the function needs for setting the enable pin, can
 * be 0-pointer if the function does not need it
 */
extern void enablePinHigh(void * dptr);

/** @brief Function sets the enable pin LOW. Note that the enable pin must be configured
 * for output (with e.g. function pinOutput)
 * @param[in] dptr ... a pointer to a data structure the function needs for setting the enable pin, can
 * be 0-pointer if the function does not need it
 */
extern void enablePinLow(void * dptr);

// ---------------------------------- I2C functions ---------------------------------------------

/** @brief Function will open the I2C master and configure for the given speed (if possible),
 * else it will reduce the speed to the available frequency
 * @param[in] dptr ... I2C_ID0 or I2C_ID1
 * @param[in] i2cClockSpeedInHz ... desired i2c clock speed in hertz
 */
extern void i2cOpen(void * dptr, uint i2cClockSpeedInHz);

/** @brief Function closes the i2c master 
 * @param[in] dptr ... a pointer to a data structure the function may need, can
 * be 0-pointer if the function does not need it
 */
extern void i2cClose(void * dptr);

/** @brief Function to read a 128 bytes == 1/4 of a 256 bin (2bytes) histogram
 * needed as reading register 0x30 will lead to register bank switching
 * on the device and the arduino uno can only read chunks of 32 bytes
 * So this function reads the quater histogram in reverse order.
 * @param[in] dptr ... a pointer to a data structure the function needs for transmitting, can
 * be 0-pointer if the function does not need it
 * @param[in] slaveAddr ... the i2c slave address to be used (7-bit)
 * @param[in] buffer ... a pointer to a buffer of minimum size of 128 bytes
 * \return 0 when successfully transmitted, else an error code 
 */
extern int8_t tmf8806ReadQuadHistogram(void * dptr, uint8_t slaveAddr, uint8_t * buffer);

/**  Return codes for i2c functions: 
 */
#define I2C_SUCCESS             0       /**< successfull execution no error */
#define I2C_ERR_DATA_TOO_LONG   -1      /**< driver cannot handle given amount of data for tx/rx */
#define I2C_ERR_SLAVE_ADDR_NAK  -2      /**< device nak'ed slave address */
#define I2C_ERR_DATA_NAK        -3      /**< device nak'ed written data */
#define I2C_ERR_OTHER           -4      /**< any other error */
#define I2C_ERR_TIMEOUT         -5      /**< timeout in waiting for slave to respond */

/** There are 2 styles of functions available:
 * 1. those that always require a register address to be specified: i2cTxReg, i2cRxReg
 * 2. the more generic (more I2C standard like) that can transmit and/or receive (here the
 *  register address if needed is the first transmitted byte): i2cTxRx
 * Only one set of those two *have to be* available. Both can be available.
 */

/** @brief I2C transmit only function.
 * @param[in] dptr a pointer to a data structure the function needs for transmitting, can
 * be 0-pointer if the function does not need it
 * @param[in] slaveAddr the i2c slave address to be used (7-bit unshifted)
 * @param[in] regAddr the register to start writing to
 * @param[in] toTx number of bytes in the buffer to transmit
 * @param[in] txData pointer to the buffer to transmit
 * \return 0 when successfully transmitted, else an error code
 */ 
extern int8_t i2cTxReg(void * dptr, uint8_t slaveAddr, uint8_t regAddr, uint16_t toTx, const uint8_t * txData);

/** @brief I2C transmit register address and receive function.
 * @param[in] dptr a pointer to a data structure the function needs for receiving, can
 * be 0-pointer if the function does not need it
 * @param slaveAddr the i2c slave address to be used (7-bit)
 * @param regAddr the register address to start reading from
 * @param toRx number of bytes in the buffer to receive
 * @param rxData pointer to the buffer to be filled with received bytes
 * \return 0 when successfully received, else an error code
 */ 
extern int8_t i2cRxReg(void * dptr, uint8_t slaveAddr, uint8_t regAddr, uint16_t toRx, uint8_t * rxData);

/** @brief I2C transmit and receive function.
 * @param dptr a pointer to a data structure the function needs for transmitting, can
 * be 0-pointer if the function does not need it
 * @param slaveAddr the i2c slave address to be used (7-bit)
 * @param toTx number of bytes in the buffer to transmit (set to 0 if receive only)
 * @param txData pointer to the buffer to transmit
 * @param toRx number of bytes in the buffer to receive (set to 0 if transmit only)
 * @param rxData pointer to the buffer to be filled with received bytes
 * \return 0 when successfully transmitted and received, else an error code
 */ 
extern int8_t i2cTxRx(void * dptr, uint8_t slaveAddr, uint16_t toTx, const uint8_t * txData, uint16_t toRx, uint8_t * rxData);


/* --------------------- functions used by the application only (not driver) -------------------------------- */
/* I.e. you must only implement these functions if you want to use the application. if you only use the 
 * c driver code you need not implement these functions. 
 */

/** @brief Function will open the serial input and clear the input pipe
 * @param[in] baudrate serial rate in baud
 */
extern void inputOpen(uint32_t baudrate);

/** @brief Function will close the serial input
 */
extern void inputClose(void);

/** @brief Function reads the next character from standard input.
 * @param[out] c pointee is set to the character read from standard input; must not be a null pointer
 * \return 1 when a character was read and written to the pointee of c, else 0 */
extern int8_t inputGetKey(char * c);

/** @brief Function sets the given pin to output.
 *  @param[in] pin to be configured as output pin.   
 */
extern void pinOutput(uint8_t pin);

/** @brief Function sets the given pin to input.
 *  @param[in] pin to be configured as input pin.   
 */
extern void pinInput(uint8_t pin);

/** @brief Function sets the given pin to high level.
 *  @param[in] pin to be used.   
 */
extern void setPinHigh(uint8_t pin);

/** @brief Function sets the given pin to low level.
 *  @param[in] pin to be used.   
 */
extern void setPinLow(uint8_t pin);

/** @brief Function registers given function handler as Interrupt Handler function for the
 *  interrupt pin
 *  @param[in] handler pointer to the interrupt service routine   
 */
inline void setInterruptHandler(gpio_irq_callback_t handler) {
#ifdef TMF8806_INT_GP
	gpio_set_irq_enabled_with_callback(TMF8806_INT_GP, GPIO_IRQ_EDGE_FALL, true, handler);
#else
    (void)handler; // not used here
#endif
}

/** @brief Function removes any Interrupt Handler function
 */
inline void clrInterruptHandler(void) {
#ifdef TMF8806_INT_GP
	gpio_set_irq_enabled_with_callback(TMF8806_INT_GP, GPIO_IRQ_EDGE_FALL, false, NULL);
#endif
}

/** @brief Function globally disables interrupts
 */
#define disableInterrupts() disable_interrupts()

/** @brief Function globally enables interrupts
 */
#define enableInterrupts() enable_interrupts()

/** @brief Function to print a single TDC channel histogram in a kind of CSV like format 
 * @param dptr a pointer to a data structure the function needs for transmitting, can
 * be 0-pointer if the function does not need it
 * @param histType type of histogram that will is in the buffer data
 * @param id the id for further identification of the histogram's TDC/channel 
 * @param data a buffer of 256 bytes that represent the histogram in little endian encoding for 16-bit
 * @param scale a scaling factor. Each raw 16-bit value needs to be shifted by this amount to the left
 * This function is directly called by the driver to dump a histogram to the UART
 */
extern void tmf8806ScaleAndPrintHistogram(void * dptr, uint8_t histType, uint8_t id, uint8_t * data, uint8_t scale);

#if defined( __cplusplus)
}
#endif

#endif  // TMF8806_SHIM_H
