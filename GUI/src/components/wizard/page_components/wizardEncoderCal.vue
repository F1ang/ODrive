<template>
  <div>
    <button class="measure-button card" @click="calibrate">{{text}}</button>
  </div>
</template>

<script>

export default {
  name: "wizardEncoderCal",
  props: {
    // 数据
    data: Object,
    // 是否正在执行校准
    calibrating: Boolean,
  },
  computed: {
    // 文本
    text() {
      return this.calibrating ? "Calibrating..." : "Calibrate Encoder";
    }
  },
  methods: {
    // 校准
    calibrate() {
      // ask ODrive to measure resistance and inductance
      this.$emit('page-comp-event', {data: "encoder calibration", axis: this.data.axis});
    },
  },
};
</script>

<style scoped>

.measure-button:active {
  background-color: var(--bg-color);
}

</style>