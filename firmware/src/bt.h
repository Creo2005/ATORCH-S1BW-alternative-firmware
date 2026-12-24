// Bluetooth is switched on and off in the menu. Off: nobody sees the device and nobody can connect.
#define BT_OFF 0x55
#define BT_ON 0xAA
// in place of the firmware function that opens the classic Bluetooth: it calls it itself after the start and after each disconnection
// The classic Bluetooth is never opened: only BLE is used.
void bt_scan(int on){(void)on;bt_command(12,0,0);bt_command(14,0,0);}
static void __attribute__((noinline)) bluetooth(void){        // once in every pass: the setting has changed or the start is over
  u32 want=BT_SET==1?BT_ON:BT_OFF;if(cap->bt==want||!BT_READY)return;
  cap->bt=want;ble_enable(want==BT_ON);bt_scan(0);
  if(want==BT_OFF&&BT_LINK)bt_command(11,0,0);               // 11 = disconnect
}
