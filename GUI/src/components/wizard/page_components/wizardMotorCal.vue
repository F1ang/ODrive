<template>
  <div>
    <button class="measure-button card" @click="calibrate">{{text}}</button>
  </div>
</template>

<script>
//import odriveEnums from "../../../assets/odriveEnums.json";
//import { putVal } from "../../../lib/odrive_utils.js"

export default {
  name: "wizardMotorCal",
  props: {
    // 数据
    data: Object,
    // 是否正在执行校准
    calibrating: Boolean,
  },
  computed: {
    // 文本
    text() {
      return this.calibrating ? "Calibrating..." : "Calibrate Motor";
    }
  },
  methods: {
    // 校准
    calibrate() {
      this.$emit('page-comp-event', {data: "motor calibration", axis: this.data.axis});
    },
  },
};
</script>

<style scoped>

.measure-button:active {
  background-color: var(--bg-color);
}

</style>