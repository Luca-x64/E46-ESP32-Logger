// Offline decoder: no serial, USB, network or hardware access.
#include "ms42_analog.h"
#include <cstdio>
#include <cstring>
int nibble(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
int main(int argc,char** argv){
 if(argc!=2 || std::strlen(argv[1])!=76){std::fprintf(stderr,"Usage: ms42_decode <38-byte-response-as-76-hex-digits-without-echo>\n");return 2;}
 uint8_t frame[38];for(size_t i=0;i<38;++i){int hi=nibble(argv[1][2*i]),lo=nibble(argv[1][2*i+1]);if(hi<0||lo<0){std::fprintf(stderr,"Invalid hex\n");return 2;}frame[i]=uint8_t(hi*16+lo);}
 Ms42::AnalogSnapshot out;auto r=Ms42::decodeAnalog(frame,38,out);
 if(r!=Ms42::AnalogResult::Ok){std::fprintf(stderr,"Decode rejected: %s\n",Ms42::analogResultName(r));return 1;}

 std::printf("{\"frame_valid\":true,\"rpm\":%u,\"coolant_raw\":%u,\"coolant_c\":%.2f",unsigned(out.rpm),unsigned(out.coolantRaw),double(out.coolantC));
 std::printf(",\"intake_c\":%.2f,\"oil_candidate_c\":%.3f,\"radiator_candidate_c\":%.2f,\"battery_v\":%.3f",double(out.intakeC),double(out.oilCandidateC),double(out.radiatorCandidateC),double(out.batteryV));
 std::printf(",\"stft_b1_pct\":%.3f,\"stft_b2_pct\":%.3f,\"maf_kg_h\":%.2f,\"injection_ms\":%.3f,\"ignition_deg\":%.2f",double(out.stftPercent[0]),double(out.stftPercent[1]),double(out.mafKgH),double(out.injectionMs),double(out.ignitionDeg));
 std::printf(",\"idle_actuator_pct\":%.2f,\"idle_duty_pct\":%.2f,\"load_mg_stroke\":%.3f,\"speed_kph\":%u,\"pedal_pct\":%.2f,\"throttle_pct\":%.2f,\"fan_raw\":%u",double(out.idleActuatorPercent),double(out.idleDutyPercent),double(out.loadMgStroke),unsigned(out.speedKph),double(out.pedalPercent),double(out.throttlePercent),unsigned(out.fanRaw));
 std::printf(",\"heater_pct\":[%.2f,%.2f,%.2f,%.2f],\"lambda_ratio\":null,\"o2_voltage\":null,\"interpretation\":\"MS42_ADX_reference\",\"independent_measurement_verified\":false}\n",double(out.heaterPercent[0]),double(out.heaterPercent[1]),double(out.heaterPercent[2]),double(out.heaterPercent[3]));return 0;
}
