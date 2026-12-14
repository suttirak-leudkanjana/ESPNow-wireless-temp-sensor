/**
/////////////////////////////////////////////////////////////////////////////
//                                                                         //
// Example CYD  ESP32-2432S028R LVGL WITH ESP-NOW                          //
// FUNCTION: CONTROL LED:RELAY: READ SEND AND RECEIVED DHTSENSOR:          //
// Design UI on Squareline Studio. LVGL V9.1                               //
// Youtube:https://www.youtube.com/@pangcrd                                //
// Github: https://github.com/pangcrd                                      //
//                                                                         //
/////////////////////////////////////////////////////////////////////////////
**/

#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#include <SPI.h>
#include "lvgl.h"
#include "ui.h"
#include <Arduino.h>
#include "ESPNOWConfig.h"


unsigned long lastRecvTime = 0; 
const unsigned long timeout = 6000; /** Set timeout for data recivied**/

unsigned long lastTouchTime = 0;
bool isDimmed = false;
/** Don't forget to set Sketchbook location in File/Preferences to the path of your UI project (the parent foder of this INO file)*/
/** Change to your screen resolution **/
static const uint16_t screenWidth  = 320;
static const uint16_t screenHeight = 240;

enum { SCREENBUFFER_SIZE_PIXELS = screenWidth * screenHeight / 10 };
static lv_color_t buf [SCREENBUFFER_SIZE_PIXELS];

TFT_eSPI tft = TFT_eSPI( screenWidth, screenHeight ); /** TFT instance **/
/** Touch screen config **/
#define XPT2046_IRQ 36 
#define XPT2046_MOSI 32
#define XPT2046_MISO 39
#define XPT2046_CLK 25
#define XPT2046_CS 33

SPIClass tsSpi = SPIClass(VSPI);
XPT2046_Touchscreen ts (XPT2046_CS, XPT2046_IRQ);

/** Run calib_touch files to get value  **/
constexpr int32_t touchScreenMinimumX = 200, touchScreenMaximumX = 3700;
constexpr int32_t touchScreenMinimumY = 240, touchScreenMaximumY = 3800;
// Negative X corrects a touch target that must be pressed to its left.
// Approximate 2 mm correction for a 2.8-inch 320x240 display; tune on hardware.
constexpr int32_t touchOffsetX = -11;
static_assert(touchScreenMaximumX > touchScreenMinimumX, "Invalid X calibration");
static_assert(touchScreenMaximumY > touchScreenMinimumY, "Invalid Y calibration"); 

/** Display flushing **/
void my_disp_flush (lv_display_t *disp, const lv_area_t *area, uint8_t *pixelmap)
{
    uint32_t w = ( area->x2 - area->x1 + 1 );
    uint32_t h = ( area->y2 - area->y1 + 1 );

    if (LV_COLOR_16_SWAP) {
        size_t len = lv_area_get_size( area );
        lv_draw_sw_rgb565_swap( pixelmap, len );
    }

    tft.startWrite();
    tft.setAddrWindow( area->x1, area->y1, w, h );
    tft.pushColors( (uint16_t*) pixelmap, w * h, true );
    tft.endWrite();

    lv_disp_flush_ready( disp );
}

/** ========== Read Touch ==========**/
void my_touch_read (lv_indev_t *indev_drv, lv_indev_data_t * data)
{
    if(ts.touched())
    {
        TS_Point p = ts.getPoint();
        // Fixed calibration: touching the screen must not change its range.
        data->point.x = constrain(map(p.x, touchScreenMinimumX, touchScreenMaximumX,
                                      0, screenWidth - 1) + touchOffsetX, 0L, long(screenWidth - 1));
        data->point.y = constrain(map(p.y, touchScreenMinimumY, touchScreenMaximumY,
                                      0, screenHeight - 1), 0L, long(screenHeight - 1));
        lastTouchTime = millis();
        data->state = LV_INDEV_STATE_PR;

        // Serial.print( "Touch x " );
        // Serial.print( data->point.x );
        // Serial.print( " y " );
        // Serial.println( data->point.y );
    }
    else
    {
        data->state = LV_INDEV_STATE_REL;
    }
}

/** Set tick routine needed for LVGL internal timings **/
static uint32_t my_tick_get_cb (void) { return millis(); }

/** Create timer for LED or Relay control **/
void led_update_cb(lv_timer_t * timer) {
     dataSend();
}

void DHTtimer(lv_timer_t * timer) { /** Display both temperature channels **/
    // Keep the slave packet unchanged: temp is channel 1, hum is channel 2.
    const float temp1 = DHTsensorRecv.temp;
    const float temp2 = DHTsensorRecv.hum;
    /** Convert float to string **/ 
    String temp1String = String(temp1, 1)+ "\u00B0C";  /** Symbol degree **/
    const char* temp1Value = temp1String.c_str();   /** Convert string to const char **/ 
    lv_label_set_text(ui_Label6, temp1Value);

    /** Temperature channel 2 **/
    String temp2String = String(temp2, 1)+ "\u00B0C";
    const char* temp2Value = temp2String.c_str();
    lv_label_set_text(ui_Label7, temp2Value);

    /** Chart display **/
    lv_chart_set_next_value(ui_Chart1, ui_Chart1_series_1, temp1);
    lv_chart_set_next_value(ui_Chart1, ui_Chart1_series_2, temp2);
    lv_chart_refresh(ui_Chart1); /** Refresh the chart **/

    if (DHTsensorRecv.id > 0){
        lv_label_set_text(ui_Label3, String(DHTsensorRecv.id).c_str());
        lv_image_set_src(ui_Image5, &ui_img_transon_png);
    } else {
        lv_label_set_text(ui_Label3, "Not found");
        lv_image_set_src(ui_Image5, &ui_img_transoff_png);
    }

}

void checkTimeOut(lv_timer_t * timer){
    
    static int lastID = -1; /** Save previous ID to avoid constant updates **/
    static bool lastConnected = false; 

    dataReceived = readSensorData(DHTsensorRecv);
    if (dataReceived) {
        DHTtimer(NULL);
        Serial.printf("Sensor RX: ID=%d Temp1=%.1f Temp2=%.1f reading=%d\n",
                      DHTsensorRecv.id, DHTsensorRecv.temp,
                      DHTsensorRecv.hum, DHTsensorRecv.readingId); 
        if (DHTsensorRecv.id > 0) {
            if (DHTsensorRecv.id != lastID) { /** Only update if ID changes **/ 
                lv_label_set_text(ui_Label3, String(DHTsensorRecv.id).c_str());
                lv_image_set_src(ui_Image5, &ui_img_transon_png);
                lastID = DHTsensorRecv.id;
            }
            lastRecvTime = millis();
            lastConnected = true;
        }
        dataReceived = false; /** Reset flag after processing **/
    } 
    else if (millis() - lastRecvTime > timeout && lastConnected) {
        lv_label_set_text(ui_Label3, "Not found");
        lv_image_set_src(ui_Image5, &ui_img_transoff_png);
        lastConnected = false;
        lastID = -1;
        DHTsensorRecv.id = 0;
        lv_label_set_text(ui_Label6, "--");
        lv_label_set_text(ui_Label7, "--");
    }
}
/** Screen brightness dimmed */
void TFT_SET_BL(uint8_t Value) {
    if (Value < 0 || Value > 100) {
      printf("TFT_SET_BL Error \r\n");
    } else {
      analogWrite(TFT_BL, Value * 2.55);
    }
  }

void powersaveMode(lv_timer_t *timer){

    // Reuse the timestamp from the LVGL touch reader; never touchRead(CS).
    if (millis() - lastTouchTime > 10000 && !isDimmed) { /** After 10 seconds of not touching, the light will decrease **/ 
        TFT_SET_BL(50);
        isDimmed = true;
    }

    if (millis() - lastTouchTime < 10000) {
        if (isDimmed) {
            TFT_SET_BL(100); /** Brightness 100%**/
            isDimmed = false;
        }
    }
}

void setup (){

    Serial.begin( 115200 );
    lv_init();

    //Initialise the touchscreen
    tsSpi.begin(XPT2046_CLK, XPT2046_MISO, XPT2046_MOSI, XPT2046_CS); /* Start second SPI bus for touchscreen */
    ts.begin(tsSpi);      /* Touchscreen init */
    ts.setRotation(3);   /* Inverted landscape orientation to match screen */

    tft.begin();         /* TFT init */
    tft.setRotation(3); /* Landscape orientation, flipped */
                                             
    

    static lv_disp_t* disp;
    disp = lv_display_create( screenWidth, screenHeight );
    lv_display_set_buffers( disp, buf, NULL, SCREENBUFFER_SIZE_PIXELS * sizeof(lv_color_t), LV_DISPLAY_RENDER_MODE_PARTIAL );
    lv_display_set_flush_cb( disp, my_disp_flush );

    //Initialize the Rotary Encoder input device. For LVGL version 9+ only
    lv_indev_t *touch_indev = lv_indev_create();
    lv_indev_set_type(touch_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(touch_indev, my_touch_read);


    lv_tick_set_cb( my_tick_get_cb );

    ui_init();
    lv_label_set_text(ui_Label3, "Not found");
    lv_label_set_text(ui_Label6, "--");
    lv_label_set_text(ui_Label7, "--");

    On_espnow();

    /** lv timer for run task */
    lv_timer_create(led_update_cb, 100, NULL);
    // Sensor display is refreshed by checkTimeOut only when a packet arrives.
    lv_timer_create(checkTimeOut,20,NULL);
    lv_timer_create(powersaveMode,100,NULL);

    Serial.println( "Setup done" );
}



void loop ()
{   
    lv_timer_handler(); /* let the GUI do its work */
    delay(5);
}
