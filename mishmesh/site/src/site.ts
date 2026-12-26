const root = import.meta.env.BASE_URL.replace(/\/$/, "");
export const at = (path: string) => `${root}/${path}`;
export const REPO = "https://github.com/burakcan/MeshCore-mishmesh";
export const MESHCORE = "https://github.com/meshcore-dev/MeshCore";
export const KOFI = "https://ko-fi.com/burak_can";

export interface Board {
  id: string; name: string; screen: string; hands: string; chip: "nrf52" | "esp32s3";
  /** Start of the release file names. */
  file: string; shot: string; bootDrive: boolean;
}
export const BOARDS: Board[] = [
  { id: "l1", name: "Wio Tracker L1", screen: "small bright OLED", hands: "joystick", chip: "nrf52", file: "WioTrackerL1", shot: "button-home", bootDrive: true },
  { id: "l1-eink", name: "Wio Tracker L1 E-Ink", screen: "2.13 inch e-paper", hands: "joystick", chip: "nrf52", file: "WioTrackerL1Eink", shot: "eink-home", bootDrive: true },
  { id: "gat562", name: "GAT562 30S Mesh Kit", screen: "small bright OLED", hands: "joystick", chip: "nrf52", file: "GAT562_30S_Mesh_Kit", shot: "button-messages", bootDrive: true },
  { id: "l2", name: "Wio Tracker L2", screen: "colour touchscreen", hands: "fingers", chip: "esp32s3", file: "Wio_Tracker_L2", shot: "touch-home", bootDrive: false },
];
