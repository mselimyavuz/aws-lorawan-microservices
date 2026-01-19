import psycopg2
import json
import os
from dotenv import load_dotenv
from typing import Dict, Any

# Load environment variables from .env file
load_dotenv()

# --- Database Connection Parameters ---
# Credentials are now sourced from the .env file
DB_HOST = os.getenv('DB_HOST')
DB_NAME = os.getenv('DB_NAME')
DB_USER = os.getenv('DB_USER')
DB_PASSWORD = os.getenv('DB_PW') 
DB_PORT = 5432

# --- Data Parsing Function ---
def parse_uplink_data(data: Dict[str, Any]) -> tuple:
    """Extracts data for the three tables from the raw JSON payload."""
    
    ids = data['end_device_ids']
    uplink = data['uplink_message']
    decoded = uplink.get('decoded_payload', {})
    
    # 1. Device Metadata for UPSERT
    device_data = {
        'dev_eui': ids['dev_eui'],
        'device_id': ids['device_id'],
        'application_id': ids['application_ids']['application_id'],
        'dev_addr': ids.get('dev_addr'),
        'last_seen_at': data['received_at'] 
    }

    # 2. Uplink Core Data (including all sensor columns)
    airtime_s = float(uplink.get('consumed_airtime', '0s').replace('s', ''))
    
    uplink_data = {
        'received_at': data['received_at'],
        'dev_eui': ids['dev_eui'],
        'f_cnt': uplink['f_cnt'],
        'f_port': uplink['f_port'],
        
        # Sensor Data Fields (Crucial: ensuring all fields are present for insertion)
        'ang_1_act': decoded.get('ang_1_act'), 
        'ang_2_act': decoded.get('ang_2_act'), 
        'ang_3_act': decoded.get('ang_3_act'), 
        'bat_act': decoded.get('bat_act'), 
        'co2_act': decoded.get('co2_act'), 
        'en1_act': decoded.get('en1_act'), 
        'en2_act': decoded.get('en2_act'), 
        'iaq_act': decoded.get('iaq_act'), 
        'pre_act': decoded.get('pre_act'), 
        'rhm_act': decoded.get('rhm_act'), 
        'tmp_act': decoded.get('tmp_act'), 
        'voc_act': decoded.get('voc_act'), 

        # Metadata Fields
        'event_type': decoded.get('event'),
        'raw_payload': uplink['frm_payload'],
        'airtime_ms': int(airtime_s * 1000),
        'correlation_ids': json.dumps(data['correlation_ids']), 
        'network_ids': json.dumps(uplink['network_ids']),         
    }
    
    # 3. Gateway Observations Data
    rx_metadata = uplink.get('rx_metadata', [])
    gateway_observations = []
    for meta in rx_metadata:
        gateway_observations.append({
            'time_rcvd': meta['received_at'],
            'gateway_id': meta['gateway_ids']['gateway_id'],
            'gateway_eui': meta['gateway_ids'].get('eui'),
            'rssi': meta.get('rssi'),
            'channel_rssi': meta.get('channel_rssi'),
            'snr': meta.get('snr'),
            'uplink_token': meta.get('uplink_token'),
            'dev_eui': ids['dev_eui'],
            'uplink_rcvd_at': data['received_at'] 
        })
        
    return device_data, uplink_data, gateway_observations

# --- Database Ingestion Logic ---
def ingest_data(device_data: Dict[str, Any], uplink_data: Dict[str, Any], gateway_observations: list):
    """Inserts all data for one uplink into the database transactionally."""
    
    conn = None
    try:
        # Connect using variables loaded from the environment
        conn = psycopg2.connect(host=DB_HOST, database=DB_NAME, user=DB_USER, password=DB_PASSWORD, port=DB_PORT)
        cur = conn.cursor()
        
        # --- 1. Upsert Device Metadata ---
        cur.execute("""
            INSERT INTO devices (dev_eui, device_id, application_id, dev_addr, last_seen_at)
            VALUES (%(dev_eui)s, %(device_id)s, %(application_id)s, %(dev_addr)s, %(last_seen_at)s)
            ON CONFLICT (dev_eui) DO UPDATE 
            SET last_seen_at = EXCLUDED.last_seen_at;
        """, device_data)
        
        # --- 2. Insert Uplink Core Data (Using keys from uplink_data dict for dynamic insertion) ---
        uplink_columns = uplink_data.keys()
        uplink_values_placeholder = ', '.join([f"%({k})s" for k in uplink_columns])
        uplink_columns_sql = ', '.join(uplink_columns)
        
        cur.execute(f"INSERT INTO uplink_data ({uplink_columns_sql}) VALUES ({uplink_values_placeholder});", uplink_data)
        
        # --- 3. Insert Gateway Observations ---
        for obs in gateway_observations:
            obs_columns = obs.keys()
            obs_values_placeholder = ', '.join([f"%({k})s" for k in obs_columns])
            obs_columns_sql = ', '.join(obs_columns)
            cur.execute(f"INSERT INTO gateway_observations ({obs_columns_sql}) VALUES ({obs_values_placeholder});", obs)
            
        conn.commit()
        print(f"Successfully ingested uplink F_CNT {uplink_data['f_cnt']} for device {uplink_data['dev_eui']}.")
        message = "success"
        success = True

    except psycopg2.Error as e:
        if conn:
            conn.rollback() 
        print(f"Database error occurred: {e}")
        message = "error"
        success = False
        
    finally:
        if conn:
            cur.close()
            conn.close()
        return success, message

def process_data_entry(raw_data: Dict[str, Any]):
    """Parses raw data and executes the transactional insertion."""
    device_data, uplink_data, gateway_observations = parse_uplink_data(raw_data)
    return ingest_data(device_data, uplink_data, gateway_observations)
