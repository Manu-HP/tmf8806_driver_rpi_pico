/*****************************************************************************
* Copyright (c) [2026] ams-OSRAM AG                                          *
* All rights are reserved.                                                   *
*                                                                            *
* FOR FULL LICENSE TEXT SEE LICENSE.TXT                                      *
******************************************************************************/
 
//
// tmf8806 raspberry pico driver example program
//

// ---------------------------------------------- includes ----------------------------------------

#include <pico/stdlib.h>		//stdio_init_all()
#include "tmf8806.h"
#include "tmf8806_app.h"


// -------------------------------------------------------------------------------------------------------------

int main(void) {
  stdio_init_all();
  setupFn(3, 0, I2C_CLK_SPEED_HZ); // log level index 3 == INFO level
  while (1)
    loopFn();
}
