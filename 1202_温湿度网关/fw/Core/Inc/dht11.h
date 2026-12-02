/**
  ******************************************************************************
  * @file    dht11.h
  ******************************************************************************
  */
#ifndef __DHT11_H
#define __DHT11_H

#include "main.h"

typedef enum
{
  DHT_OK = 0,
  DHT_ERR_NO_RESPONSE,
  DHT_ERR_TIMEOUT,
  DHT_ERR_CHECKSUM
} DHT_Status;

void       DHT11_Init(void);
DHT_Status DHT11_Read(uint8_t *temp, uint8_t *humi);

#endif
