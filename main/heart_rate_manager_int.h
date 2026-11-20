#define HRM_TIMEOUT         10

// Below this strap battery percentage (read once per BLE connection from
// the Battery Service) the blue LED alert blinks every minute.
#define HRM_BATTERY_ALERT_PCT   5

typedef struct
{
    uint8_t heart_rate;
    int64_t heart_rate_ts;
}
hrm_source_t;

typedef struct
{
    hrm_source_t sources[HRM_NUM_SOURCES];
    state_manager_handle_t sm_handle;
    portMUX_TYPE mux;
    uint8_t battery_pct;
    bool battery_valid;
}
heart_rate_driver_t;
