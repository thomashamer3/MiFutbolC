<script setup>
// "vista" recorta la misma cancha (105 x 68 m) para que cada separador muestre otra zona.
defineProps({ vista: { type: String, default: '0 4.5 105 59' } })
</script>

<template>
  <div class="slidev-layout cancha">
    <svg :viewBox="vista" preserveAspectRatio="xMidYMid slice" aria-hidden="true">
      <rect v-for="i in 6" :key="i" :x="(i - 1) * 17.5" y="-20" width="8.75" height="108" class="franja" />
      <g class="cal">
        <rect x="0" y="0" width="105" height="68" />
        <path d="M52.5 0V68M0 13.84H16.5V54.16H0M105 13.84H88.5V54.16H105M0 24.84H5.5V43.16H0M105 24.84H99.5V43.16H105" />
        <circle cx="52.5" cy="34" r="9.15" />
        <path d="M16.5 26.69A9.15 9.15 0 0 1 16.5 41.31M88.5 26.69A9.15 9.15 0 0 0 88.5 41.31" />
        <path d="M0 1A1 1 0 0 0 1 0M104 0A1 1 0 0 0 105 1M0 67A1 1 0 0 1 1 68M104 68A1 1 0 0 1 105 67" />
      </g>
    </svg>
    <div class="texto"><slot /></div>
  </div>
</template>
