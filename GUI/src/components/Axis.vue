<template>
  <div
    class="axis"
    @click.self="showError = !showError"
    :class="{ inactive: !connected, noError: !error, error: error }"
  >
    {{ axis }}
    <div
      v-show="showError"
      class="error-popup card"
      @click.self="showError = !showError"
    >
      <clear-errors :data="{ axis: axis }" />
      axis:
      <span :class="{ noError: !axisError, error: axisError }">{{
        axisErrorMsg
      }}</span>
      <br />motor:
      <span :class="{ noError: !motorError, error: motorError }">{{
        motorErrorMsg
      }}</span>
      <br />encoder:
      <span :class="{ noError: !encoderError, error: encoderError }">{{
        encoderErrorMsg
      }}</span>
      <br />controller:
      <span :class="{ noError: !controllerError, error: controllerError }">{{
        controllerErrorMsg
      }}</span>
    </div>
  </div>
</template>

<script>
import odriveEnums from "../assets/odriveEnums.json";
import clearErrors from "./clearErrors.vue";
import { getVal, fetchParam } from "../lib/odrive_utils";

export default {
  name: "Axis",
  components: {
    clearErrors,
  },
  props: ["axis", "odrives"],
  // 返回组件实例的初始状态
  data() {
    return {
      // 显示错误
      showError: false,
      // 轴误差
      axisErr: undefined,
      // 电机误差
      motorErr: undefined,
      // 控制器误差
      controllerErr: undefined,
      // 编码器误差
      encoderErr: undefined,
    };
  },
  methods: {
    // 获取错误字符串，errCode 表示操作返回的错误码，errType 表示误差类型
    getErrorString(errCode, errType) {
      // 返回值报文
      let retMsg = "none";

      if (errCode != 0) {
        // we got an error!
        // mask errors depending on which page is active
        // 错误列表
        let errs = [];
        // name 表示名称，value 表示值
        for (const [name, value] of Object.entries(odriveEnums)) {
          if (name.includes(errType) && errCode & value) {
            errs.push(name);
          }
        }
        retMsg = errs.join(", ");
      }

      return retMsg;
    },
  },
  computed: {
    // 已连接
    connected() {
      return this.$store.state.ODrivesConnected[this.axis.split(".")[0]];
    },
    // 轴错误报文
    axisErrorMsg() {
      // 操作返回的错误码
      let errCode = this.axisErr;

      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.AXIS_ERROR_MOTOR_FAILED;
        errCode &= ~odriveEnums.AXIS_ERROR_ENCODER_FAILED;
      }

      return this.getErrorString(errCode, 'AXIS_ERROR');
    },
    // 电机错误报文
    motorErrorMsg() {
      // 操作返回的错误码
      let errCode = this.motorErr;

      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.MOTOR_ERROR_PHASE_RESISTANCE_OUT_OF_RANGE;
        errCode &= ~odriveEnums.MOTOR_ERROR_PHASE_INDUCTANCE_OUT_OF_RANGE;
      }

      return this.getErrorString(errCode, 'MOTOR_ERROR');
    },
    // 编码器错误报文
    encoderErrorMsg() {
      // 操作返回的错误码
      let errCode = this.encoderErr;

      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.ENCODER_ERROR_CPR_POLEPAIRS_MISMATCH;
        errCode &= ~odriveEnums.ENCODER_ERROR_NO_RESPONSE;
      }

      return this.getErrorString(errCode, 'ENCODER_ERROR');
    },
    // 控制器错误报文
    controllerErrorMsg() {
      // 操作返回的错误码
      let errCode = this.controllerErr;

      return this.getErrorString(errCode, 'CONTROLLER_ERROR');
    },
    // 轴错误
    axisError() {
      // 操作返回的错误码
      let errCode = this.axisErr;
      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.AXIS_ERROR_MOTOR_FAILED;
        errCode &= ~odriveEnums.AXIS_ERROR_ENCODER_FAILED;
      }
      return errCode != 0;
    },
    // 电机错误
    motorError() {
      // 操作返回的错误码
      let errCode = this.motorErr;
      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.MOTOR_ERROR_PHASE_RESISTANCE_OUT_OF_RANGE;
        errCode &= ~odriveEnums.MOTOR_ERROR_PHASE_INDUCTANCE_OUT_OF_RANGE;
      }
      return errCode != 0;
    },
    // 编码器错误
    encoderError() {
      // 操作返回的错误码
      let errCode = this.encoderErr;
      if (this.$store.state.currentDash == "Wizard") {
        errCode &= ~odriveEnums.ENCODER_ERROR_CPR_POLEPAIRS_MISMATCH;
        errCode &= ~odriveEnums.ENCODER_ERROR_NO_RESPONSE;
      }
      return errCode != 0;
    },
    // 控制器错误
    controllerError() {
      // 操作返回的错误码
      let errCode = this.controllerErr;
      return errCode != 0;
    },
    // 错误
    error() {
      return (
        this.axisError ||
        this.motorError ||
        this.encoderError ||
        this.controllerError
      );
    },
  },
  // 创建
  created() {
    // set up timeout loop for grabbing axis error values
    // 更新轴状态
    let update = () => {
      // Do we have an active connection to the ODrive that contains this axis?
      if (this.$store.state.ODrivesConnected[this.axis.split(".")[0]]) {
        fetchParam(this.axis + ".error");
        fetchParam(this.axis + ".motor.error");
        fetchParam(this.axis + ".controller.error");
        fetchParam(this.axis + ".encoder.error");
        this.axisErr = getVal(this.axis + ".error");
        this.motorErr = getVal(this.axis + ".motor.error");
        this.controllerErr = getVal(this.axis + ".controller.error");
        this.encoderErr = getVal(this.axis + ".encoder.error");
      }
    };
    this.cyclicUpdate = setInterval(update, 1000);
  },
  // 组件销毁前清理资源
  beforeDestroy() {
    clearInterval(this.cyclicUpdate);
  }
};
</script>

<style scoped>
.axis {
  padding: 5px 10px;
  border: 2px black;
  cursor: pointer;
}

.axis:active {
  background-color: var(--bg-color);
}

.noError {
  color: green;
}

.error {
  color: red;
  font-weight: bold;
}

.error-popup {
  position: absolute;
  bottom: 2rem;
  color: black;
  margin-left: 0px;
}

.inactive {
  color: grey;
}
</style>