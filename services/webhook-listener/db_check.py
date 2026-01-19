import psycopg2
import os
from dotenv import load_dotenv
from datetime import datetime, timedelta, timezone

# Load environment variables (DB credentials)
load_dotenv() 

# --- Database Connection Parameters ---
DB_HOST = os.getenv('DB_HOST')
DB_NAME = os.getenv('DB_NAME')
DB_USER = os.getenv('DB_USER')
DB_PASSWORD = os.getenv('DB_PW') 
DB_PORT = 5432

# --- Check Parameters ---
# Use one of the devices that should be sending data
TARGET_DEV_EUI = '1C4D4C075F1C6D45' 
TIME_WINDOW_MINUTES = 10 # Check for entries in the last 10 minutes

def check_db_health(target_dev_eui: str, time_window_minutes: int):
    """Connects to the DB, checks recent data, and reports status."""
    conn = None
    try:
        print(f"--- Running Database Health Check for {DB_NAME} ---")
        print(f"Attempting connection to: {DB_HOST}:{DB_PORT} as user {DB_USER}")
        
        # 1. CONNECTIVITY CHECK
        conn = psycopg2.connect(
            host=DB_HOST, 
            database=DB_NAME, 
            user=DB_USER, 
            password=DB_PASSWORD, 
            port=DB_PORT,
            connect_timeout=5 # Set a timeout for rapid failure detection
        )
        cur = conn.cursor()
        print("Connection and Authentication Successful.")
        
        # Calculate the time boundary (10 minutes ago, in UTC)
        now_utc = datetime.now(timezone.utc)
        time_limit = now_utc - timedelta(minutes=time_window_minutes)
        
        # 2. DATA INTEGRITY AND INDEX CHECK (Time-Series Query)
        # This query is designed to hit the hypertable's time and device indexes.
        query = f"""
        SELECT
            received_at,
            f_cnt,
            tmp_act,
            co2_act
        FROM uplink_data
        WHERE
            dev_eui = %s AND
            received_at >= %s
        ORDER BY received_at DESC
        LIMIT 5;
        """
        
        cur.execute(query, (target_dev_eui, time_limit))
        results = cur.fetchall()
        
        print("-" * 50)
        print(f"Data Check (Last {time_window_minutes} min for EUI: {target_dev_eui}):")

        if results:
            print(f"Found {len(results)} recent entr{'y' if len(results) == 1 else 'ies'} in the hypertable.")
            print("\nRecent Entries:")
            print("-----------------------------------------------------------------------")
            for ts, fcnt, temp, co2 in results:
                # Use strftime to format the timestamp for clean output
                print(f"| Time: {ts.strftime('%Y-%m-%d %H:%M:%S.%f %Z')} | F_CNT: {fcnt:<8} | Temp: {temp:5.2f}°C | CO2: {co2:5.1f} |")
            print("-----------------------------------------------------------------------")
            
        else:
            print("No entries found in the last 10 minutes.")
            print(f"Ensure the hook is running and sending data for device {target_dev_eui}.")

    except psycopg2.OperationalError as e:
        print("❌ CRITICAL FAILURE: Operational Error.")
        print(f"Details: {e}")
        print("ACTION: Check PostgreSQL service, IP address, and EC2 Security Group rules.")
        
    except psycopg2.ProgrammingError as e:
        print("❌ CRITICAL FAILURE: Programming Error (Schema/Query).")
        print(f"Details: {e}")
        print("ACTION: Check if the table and columns exist on the database server.")
        
    except Exception as e:
        print(f"❌ AN UNEXPECTED ERROR OCCURRED: {e}")
        
    finally:
        if conn:
            cur.close()
            conn.close()
            print("\nConnection closed.")

if __name__ == '__main__':
    # You can quickly change the target EUI or time window here for specific debugging
    check_db_health(TARGET_DEV_EUI, TIME_WINDOW_MINUTES)
