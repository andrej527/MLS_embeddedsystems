#include <LovyanGFX.hpp>

#define LCD_RST GPIO_NUM_11

class LGFX : public lgfx::LGFX_Device {
    lgfx::Panel_ILI9225 _panel;
    lgfx::Bus_SPI _bus;

public:
LGFX() {
    {
auto bcfg = _bus.config();

bcfg.pin_sclk = 19;
bcfg.pin_mosi = 20;
bcfg.pin_dc   = 21;

_bus.config(bcfg);
_panel.setBus(&_bus);
}
{
auto pcfg = _panel.config();

 pcfg.pin_cs = 10;
 pcfg.pin_rst = 11;
 pcfg.panel_width      =   176;
 pcfg.panel_height     =   220;

_panel.config(pcfg);
}
setPanel(&_panel);
}

void apply_extra_init() {
    auto write = [this](uint8_t cmd, uint16_t dat){ writeCommand16(cmd); writeData16(dat);};

    // Initialization Code
    if (LCD_RST > 0) {
        gpio_set_direction(LCD_RST, GPIO_MODE_OUTPUT);
        gpio_set_level(LCD_RST, 1); // Pull the reset pin high to release the ILI9225C from the reset status
        vTaskDelay(1); 
        gpio_set_level(LCD_RST, 0); // Pull the reset pin low to reset ILI9225
        vTaskDelay(pdMS_TO_TICKS(10));
        gpio_set_level(LCD_RST, 1); // Pull the reset pin high to release the ILI9225C from the reset status
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    /* Start Initial Sequence */
    // Set SS bit and direction output from S528 to S1 
    startWrite();
    write(0x10u, 0x0000); // Set SAP,DSTB,STB
    write(0x11u, 0x0000); // Set APON,PON,AON,VCI1EN,VC
    write(0x12u, 0x0000); // Set BT,DC1,DC2,DC3
    write(0x13u, 0x0000); // Set GVDD
    write(0x14u, 0x0000); // Set VCOMH/VCOML voltage
    endWrite();
    vTaskDelay(pdMS_TO_TICKS(40)); 

    // Power-on sequence
    startWrite();
    write(0x11u, 0x0018); // Set APON,PON,AON,VCI1EN,VC
    write(0x12u, 0x6121); // Set BT,DC1,DC2,DC3
    write(0x13u, 0x006F); // Set GVDD   /*007F 0088 */
    write(0x14u, 0x495F); // Set VCOMH/VCOML voltage
    write(0x10u, 0x0800); // Set SAP,DSTB,STB
    endWrite();
    vTaskDelay(pdMS_TO_TICKS(10));
    startWrite();
    write(0x11u, 0x103B); // Set APON,PON,AON,VCI1EN,VC
    endWrite();
    vTaskDelay(pdMS_TO_TICKS(50));

    startWrite();
    write(0x01u, 0x011C); // set the display line number and display direction
    write(0x02u, 0x0100); // set 1 line inversion
    write(0x03u, 0x1038); // set GRAM write direction and BGR=1.
    write(0x07u, 0x0000); // Display off
    write(0x08u, 0x0808); // set the back porch and front porch
    write(0x0Bu, 0x1100); // set the clocks number per line
    write(0x0Cu, 0x0000); // CPU interface
    write(0x0Fu, 0x0D01); // Set Osc  /*0e01*/
    write(0x15u, 0x0020); // Set VCI recycling
    write(0x20u, 0x0000); // RAM Address
    write(0x21u, 0x0000); // RAM Address

    // Set GRAM area 
    write(0x30u, 0x0000); 
    write(0x31u, 0x00DB); 
    write(0x32u, 0x0000); 
    write(0x33u, 0x0000); 
    write(0x34u, 0x00DB); 
    write(0x35u, 0x0000); 
    write(0x36u, 0x00AF); 
    write(0x37u, 0x0000); 
    write(0x38u, 0x00DB); 
    write(0x39u, 0x0000); 

    /* Set GAMMA curve */
    write(0x50u, 0x0000); 
    write(0x51u, 0x0808); 
    write(0x52u, 0x080A); 
    write(0x53u, 0x000A); 
    write(0x54u, 0x0A08); 
    write(0x55u, 0x0808); 
    write(0x56u, 0x0000); 
    write(0x57u, 0x0A00); 
    write(0x58u, 0x0710); 
    write(0x59u, 0x0710); 

    write(0x07u, 0x0012); 
    endWrite();
    vTaskDelay(pdMS_TO_TICKS(50)); 
    startWrite();
    write(0x07u, 0x1017);
    endWrite();

    clear();
  }
};